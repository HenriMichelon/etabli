/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module etabli.app.applications;

import std;
import etabli.app.launcher_file;
import etabli.app.applications.category_window;
import etabli.app.applications.events;
import etabli.app.applications.tool_catalog;
import etabli.app.events;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.context;
import etabli.directory_watcher;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.locale;
import etabli.log;
import etabli.main_loop;
import etabli.running_applications;
import etabli.native_window;
import etabli.app.session_windows;
import etabli.app.preferences;
import etabli.ui.core;
import etabli.ui.tooltip;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.window_event;

namespace etabli {
    Applications::Applications(
        NativeWindow &desktop,
        SessionWindows &windows,
        const WindowStateStore &windowStates,
        const theme::Theme &appearance,
        ui::TooltipManager &tooltips,
        std::function<Rect()> getWorkspace,
        std::function<Rect(const std::optional<WindowState> &)> getInitialWindowRect)
        : desktop{desktop},
          windows{windows},
          windowStates{windowStates},
          appearance{appearance},
          tooltips{tooltips},
          getWorkspace{std::move(getWorkspace)},
          getInitialWindowRect{std::move(getInitialWindowRect)} {
        updateCatalogWatchers();
        loadApplicationFavorites();
        subscriptions.subscribe(APPLICATION_LAUNCHERS_CHANGED, [this](const auto &) {
            updateCatalogWatchers();
            catalogReloadRequested = true;
        });
        subscriptions.subscribe(SET_APPLICATION_FAVORITE, [this](const auto &event) {
            setApplicationFavorite(event.payload);
        });
        subscriptions.subscribe(OPEN_CATEGORY, [this](const auto &event) {
            const auto &request = event.payload;
            if (!openCategory(
                    request.id,
                    {},
                    request.source ? this->windows.find(*request.source) : nullptr,
                    request.replaceSource)) {
                ctx().events.push(TOOL_LAUNCH_FAILED, {request.id, {}});
            }
        });
        subscriptions.subscribe(LAUNCH_TOOL, [this](const auto &event) { launch(event.payload); });
#ifdef _WIN32
        subscriptions.subscribe(LAUNCH_TOOL_ELEVATED, [this](const auto &event) { launch(event.payload, true); });
#endif
        subscriptions.subscribe(SHOW_WAIT_CURSOR, [this](const auto &) { showWaitCursor(); });
        subscriptions.subscribe(MainLoop::PROCESS, [this](const auto &) {
            refreshCatalog();
            updateExternalLaunches();
            updateExternalRestore();
            if (waitCursorDeadline && std::chrono::steady_clock::now() >= *waitCursorDeadline) {
                clearWaitCursor();
            }
        });
    }

    void Applications::updateCatalogWatchers() {
        std::set<std::pair<std::filesystem::path, bool>> roots;
        for (const auto &directory : catalogDirectories) {
            auto root = directory;
            std::error_code error;
            while (!root.empty() && !std::filesystem::is_directory(root, error)) {
                if (root == root.parent_path()) {
                    root.clear();
                } else {
                    root = root.parent_path();
                }
            }
            if (!root.empty()) {
                roots.emplace(root, root == directory);
                if (root == directory && root.has_relative_path()) {
                    roots.emplace(root.parent_path(), false);
                }
            }
        }
        std::erase_if(catalogWatchers, [&roots](const auto &entry) { return !roots.contains(entry.first); });
        for (const auto &[root, recursive] : roots) {
            if (catalogWatchers.contains({root, recursive})) {
                continue;
            }
            try {
                catalogWatchers.emplace(
                    std::pair{root, recursive},
                    std::make_unique<DirectoryWatcher>(root, DirectoryWatcher::Options{.recursive = recursive}));
            } catch (const std::exception &error) {
                Log::warning("Could not watch the application catalog: ", error.what());
            }
        }
    }

    void Applications::refreshCatalog() {
        bool changed{};
        for (const auto &[source, watcher] : catalogWatchers) {
            const auto batch = watcher->takeChanges();
            if (!batch) {
                continue;
            }
            const auto &[root, recursive] = source;
            changed |= recursive || batch->rescan || std::ranges::any_of(batch->changes, [&](const auto &change) {
                           return std::ranges::any_of(catalogDirectories, [&](const auto &directory) {
                               const auto relative = directory.lexically_relative(root);
                               return !relative.empty() && *relative.begin() == std::filesystem::u8path(change.path);
                           });
                       });
        }
        try {
            if (changed) {
                updateCatalogWatchers();
                catalogReloadRequested = true;
            }
            if (catalogLoad.valid()) {
                if (catalogLoad.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
                    return;
                }
                catalog = catalogLoad.get();
                catalogReady = true;
                for (const auto &category : categories) {
                    category->refreshCatalog();
                }
                for (const auto &entry : std::exchange(pendingExternalRestores, {})) {
                    restoreExternalSession(entry);
                }
            }
            if (catalogReloadRequested) {
                catalogReloadRequested = false;
                catalogLoad = std::async(std::launch::async, [] { return ToolCatalog{true}; });
            }
        } catch (const std::exception &error) {
            const auto title = _T("etabli_application_catalog_failed");
            if (!categories.empty()) {
                ctx().events.push(SHOW_ERROR_DIALOG, {title, error.what(), categories.back()->weak_from_this()});
            } else if (!catalogReady) {
                ctx().events.push(SHOW_ERROR_DIALOG, {title, error.what()});
            } else {
                Log::warning(title, " ", error.what());
            }
        }
    }

    void Applications::loadApplicationFavorites() {
        try {
            applicationFavorites = preferences.getApplicationFavorites();
        } catch (const std::exception &error) {
            std::clog << error.what() << '\n';
        }
    }

    void Applications::setApplicationFavorite(const ApplicationFavoriteRequest &request) {
        if (!catalog.find(DesktopEntryKind::TOOL, request.id)) {
            return;
        }
        auto updated = applicationFavorites;
        const auto existing = std::ranges::find(updated, request.id);
        if (request.favorite) {
            if (existing != updated.end()) {
                return;
            }
            updated.push_back(request.id);
        } else {
            if (existing == updated.end()) {
                return;
            }
            updated.erase(existing);
        }

        try {
            preferences.setApplicationFavorites(updated);
        } catch (const std::exception &error) {
            ctx().events.push(APPLICATION_FAVORITES_SAVE_FAILED, std::string{error.what()});
            return;
        }
        applicationFavorites = std::move(updated);
        for (const auto &category : categories) {
            category->setFavorites(applicationFavorites);
        }
        ctx().events.push(APPLICATION_FAVORITES_SAVED);
    }

    void Applications::launch(
        const std::string &id,
        bool elevated) {
        const auto *entry = catalog.find(DesktopEntryKind::TOOL, id);
        if (!entry) {
            clearWaitCursor();
            ctx().events.push(TOOL_LAUNCH_FAILED, {id, {}});
            return;
        }

        if (id == CALENDAR_TOOL_ID) {
            ctx().events.push(OPEN_CALENDAR);
            return;
        }
        if (id == LOG_TOOL_ID) {
            ctx().events.push(OPEN_LOG);
            return;
        }
        if (id == TERMINAL_TOOL_ID) {
            ctx().events.push(OPEN_TERMINAL);
            return;
        }
        if (id == SCREENSHOT_TOOL_ID) {
            ctx().events.push(OPEN_SCREENSHOT);
            return;
        }
        if (id == LOCK_TOOL_ID) {
            ctx().events.push(REQUEST_SESSION_ACTION, SessionAction::LOCK);
            return;
        }
        auto pending = launchExternal(*entry, elevated);
        if (!pending) {
            clearWaitCursor();
            return;
        }
        pendingLaunches.push_back(std::move(*pending));
        showWaitCursor();
    }

    std::optional<Applications::PendingLaunch> Applications::launchExternal(
        const DesktopEntry &entry,
        [[maybe_unused]] bool elevated) {
        try {
            PendingLaunch pending{entry.id, entry.label, {}};
#ifdef _WIN32
            std::packaged_task<ExternalLaunch()> task {
                [catalog = this->catalog, entry, elevated] {
#else
            std::packaged_task<ExternalLaunch()> task{[catalog = this->catalog, entry] {
#endif
                    ExternalLaunch result;
                    result.applicationIds = catalog.getWindowApplicationIds(entry);
#ifdef _WIN32
                    const auto processId = catalog.launch(entry, elevated);
#else
                const auto processId = catalog.launch(entry);
#endif
                    if (processId) {
                        result.processIds.insert(processId);
                    }
                    return result;
                }
            };
            pending.result = task.get_future();
            std::thread{std::move(task)}.detach();
            return pending;
        } catch (const std::exception &error) {
            reportLaunchFailure(entry.id, entry.label, error);
            return std::nullopt;
        }
    }

    bool Applications::finishExternalLaunch(PendingLaunch &pending) {
        try {
            auto result = pending.result.get();
            auto &launch = externalLaunches[pending.id];
            launch.applicationIds = std::move(result.applicationIds);
            launch.processIds.merge(result.processIds);
            return true;
        } catch (const std::exception &error) {
            reportLaunchFailure(pending.id, pending.label, error);
            return false;
        }
    }

    void Applications::reportLaunchFailure(
        const std::string &id,
        const std::string &label,
        const std::exception &error) {
        Log::warning("Could not launch ", id, ": ", error.what());
        ctx().events.push(TOOL_LAUNCH_FAILED, {label, error.what()});
    }

    void Applications::updateExternalLaunches() {
        for (auto pending = pendingLaunches.begin(); pending != pendingLaunches.end();) {
            if (pending->result.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
                ++pending;
                continue;
            }
            if (finishExternalLaunch(*pending)) {
                showWaitCursor();
                ctx().events.push(TOOL_LAUNCHED);
            } else {
                clearWaitCursor();
            }
            pending = pendingLaunches.erase(pending);
        }
    }

    int Applications::getExternalMatch(
        const ExternalLaunch &launch,
        const ExternalApplicationWindow &window) {
        if (window.processId && launch.processIds.contains(window.processId)) {
            return 2;
        }
        const auto normalize = [](std::string value) {
            if (value.ends_with(".desktop")) {
                value.resize(value.size() - std::string_view{".desktop"}.size());
            }
            for (auto &character : value) {
                if (character >= 'A' && character <= 'Z') {
                    character = static_cast<char>(character - 'A' + 'a');
                }
            }
            return value;
        };
        for (const auto &id : window.applicationIds) {
            if (!id.empty() && std::ranges::any_of(launch.applicationIds, [&](const auto &candidate) {
                    return normalize(candidate) == normalize(id);
                })) {
                return 1;
            }
        }
        return 0;
    }

    void Applications::appendExternalSession(std::vector<SessionWindow> &session) const {
        session.append_range(pendingExternalRestores);
        if (externalLaunches.empty()) {
            return;
        }
        for (const auto &[id, restore] : externalRestores) {
            session.append_range(restore.windows);
        }
        const auto windows = getExternalApplicationWindows(desktop.handles());
        if (!windows) {
            Log::warning("Could not retrieve external windows while saving the session");
            return;
        }
        for (const auto &window : *windows) {
            if (window.rect.width <= 0 || window.rect.height <= 0) {
                continue;
            }
            auto best = externalLaunches.end();
            int score{};
            for (auto candidate = externalLaunches.begin(); candidate != externalLaunches.end(); ++candidate) {
                const auto match = getExternalMatch(candidate->second, window);
                if (match > score) {
                    best = candidate;
                    score = match;
                }
            }
            if (best != externalLaunches.end()) {
                session.push_back({
                    {std::string{WindowStateStore::EXTERNAL_APPLICATION_SESSION_KIND}, best->first},
                    std::u8string{window.title.begin(), window.title.end()},
                    {.rect = window.rect, .selection = window.maximized ? "maximized" : ""},
                });
            }
        }
    }

    void Applications::restoreExternalSession(const SessionWindow &entry) {
        const auto &rect = entry.state.rect;
        if (std::abs(rect.x) > 100000000.0f || std::abs(rect.y) > 100000000.0f || rect.width < 1.0f ||
            rect.width > 65535.0f || rect.height < 1.0f || rect.height > 65535.0f) {
            return;
        }
        if (!catalogReady) {
            pendingExternalRestores.push_back(entry);
            return;
        }
        const auto *app = catalog.find(DesktopEntryKind::TOOL, entry.identity.key);
        if (!app || app->target.empty()) {
            return;
        }
        externalLaunches[app->id].applicationIds = catalog.getWindowApplicationIds(*app);
        externalRestores[app->id].windows.push_back(entry);
        externalRestoreDeadline = std::chrono::steady_clock::now() + std::chrono::seconds{30};
    }

    void Applications::cancelExternalRestore() {
        pendingExternalRestores.clear();
        externalRestores.clear();
        restoredWindowIds.clear();
    }

    void Applications::updateExternalRestore() {
        const auto now = std::chrono::steady_clock::now();
        if (externalRestores.empty() || now < nextExternalPoll) {
            return;
        }
        nextExternalPoll = now + std::chrono::milliseconds{250};
        if (now >= externalRestoreDeadline) {
            for (const auto &[id, restore] : externalRestores) {
                Log::warning("Could not restore ", restore.windows.size(), " window(s) for ", id);
            }
            cancelExternalRestore();
            ctx().events.push(EXTERNAL_SESSION_RESTORE_INCOMPLETE);
            return;
        }

        const auto windows = getExternalApplicationWindows(desktop.handles());
        for (auto current = externalRestores.begin(); current != externalRestores.end();) {
            auto &[id, restore] = *current;
            if (restore.pendingLaunch &&
                restore.pendingLaunch->result.wait_for(std::chrono::seconds{0}) == std::future_status::ready) {
                if (!finishExternalLaunch(*restore.pendingLaunch)) {
                    current = externalRestores.erase(current);
                    continue;
                }
                restore.pendingLaunch.reset();
                restore.nextLaunch = now + std::chrono::seconds{3};
                if (!windows) {
                    Log::warning("Could not retrieve external window geometry for ", id);
                    ctx().events.push(EXTERNAL_SESSION_RESTORE_INCOMPLETE);
                    current = externalRestores.erase(current);
                    continue;
                }
            }
            if (windows) {
                for (auto saved = restore.windows.begin(); saved != restore.windows.end();) {
                    const ExternalApplicationWindow *best{};
                    int score{};
                    const auto matchesTitle = [](const SessionWindow &entry, const ExternalApplicationWindow &window) {
                        return !entry.directory.empty() &&
                               std::ranges::equal(entry.directory, window.title, [](char8_t left, char right) {
                                   return left == static_cast<char8_t>(right);
                               });
                    };
                    for (const auto &window : *windows) {
                        if (restoredWindowIds.contains(window.id)) {
                            continue;
                        }
                        auto match = getExternalMatch(externalLaunches.at(id), window);
                        if (!match || std::ranges::any_of(externalRestores, [&](const auto &other) {
                                return other.first != id &&
                                       getExternalMatch(externalLaunches.at(other.first), window) > match;
                            })) {
                            continue;
                        }
                        if (matchesTitle(*saved, window)) {
                            match += 2;
                        } else if (std::ranges::any_of(restore.windows, [&](const auto &entry) {
                                       return matchesTitle(entry, window);
                                   })) {
                            continue;
                        }
                        if (match > score) {
                            best = &window;
                            score = match;
                        }
                    }
                    if (best && best->place(saved->state.rect, saved->state.selection == "maximized")) {
                        restoredWindowIds.insert(best->id);
                        saved = restore.windows.erase(saved);
                    } else {
                        ++saved;
                    }
                }
            }
            if (restore.windows.empty()) {
                if (restore.pendingLaunch) {
                    ++current;
                } else {
                    current = externalRestores.erase(current);
                }
                continue;
            }

            const auto *app = catalog.find(DesktopEntryKind::TOOL, id);
            if (!app) {
                current = externalRestores.erase(current);
                continue;
            }
            if (!restore.launchesRemaining) {
                restore.launchesRemaining = restore.windows.size();
            }
            if (!restore.pendingLaunch && *restore.launchesRemaining && now >= restore.nextLaunch) {
                restore.pendingLaunch = launchExternal(*app);
                if (!restore.pendingLaunch) {
                    current = externalRestores.erase(current);
                    continue;
                }
                --*restore.launchesRemaining;
            }
            ++current;
        }
        if (externalRestores.empty()) {
            restoredWindowIds.clear();
        }
    }

    void Applications::showWaitCursor() {
        windows.setMouseCursorOverride(MouseCursor::wait);
        waitCursorDeadline = std::chrono::steady_clock::now() + std::chrono::seconds{1};
    }

    void Applications::clearWaitCursor() {
        waitCursorDeadline.reset();
        windows.setMouseCursorOverride(std::nullopt);
    }

    std::shared_ptr<ui::Window> Applications::openCategory(
        const std::string &id,
        std::optional<WindowState> restoredState,
        NativeWindow *source,
        const std::shared_ptr<ui::FloatingWindow> &replaceSource) {
        const auto open = std::ranges::find(categories, std::string_view{id}, &CategoryWindow::getCategoryId);
        if (open != categories.end()) {
            activateCategory(id, source);
            return *open;
        }

        const DesktopEntry applications{
            .kind = DesktopEntryKind::CATEGORY,
            .label = "etabli_applications",
        };
        const DesktopEntry *entry = &applications;
        if (id == ALL_APPLICATIONS_ENTRY.id) {
            entry = &ALL_APPLICATIONS_ENTRY;
        } else if (id == CATEGORIES_ENTRY.id) {
            entry = &CATEGORIES_ENTRY;
        } else if (!id.empty()) {
            entry = catalog.find(DesktopEntryKind::CATEGORY, id);
        }
        if (!entry) {
            return {};
        }

        const auto saved = restoredState ? restoredState : windowStates.load({std::string{SESSION_KIND}, id});
        const auto category = std::make_shared<CategoryWindow>(
            *entry,
            catalog,
            applicationFavorites,
            getWorkspace(),
            getInitialWindowRect(saved),
            saved && saved->listView,
            saved ? saved->zoom : 1.0f,
            saved && saved->showHiddenFiles,
            appearance,
            tooltips);
        category->setDefaultKeyboardCloseEnabled(false);
        windows.attach(category, {std::string{SESSION_KIND}, id}, {}, {}, replaceSource);
        if (saved) {
            category->setScrollPosition(saved->scrollPosition);
        }
        category->subscribe(
            ui::UIEvent::OnGotFocus,
            category->id,
            [this, weak = std::weak_ptr{category}](const auto &) {
                if (const auto focused = weak.lock(); focused && focused->hasWindowFocus()) {
                    activateCategory(focused->getCategoryId(), &focused->getNativeWindow());
                }
            });
        category->subscribe(ui::UIEvent::OnClose, category->id, [this, id](const auto &) { closeCategory(id); });
        const auto save = [this, weak = std::weak_ptr{category}](const auto &) {
            if (const auto changed = weak.lock()) {
                saveCategoryState(*changed);
            }
        };
        category->subscribe(ui::FloatingWindow::OnGeometryCommitted, category->id, save);
        category->subscribe(CATEGORY_VIEW_CHANGED, category->id, save);
        categories.push_back(category);
        windows.activate(category, source);
        return category;
    }

    void Applications::activateCategory(
        std::string_view id,
        NativeWindow *source) {
        const auto category = std::ranges::find(categories, std::string_view{id}, &CategoryWindow::getCategoryId);
        if (category != categories.end()) {
            windows.activate(*category, source);
            categories.splice(categories.end(), categories, category);
        }
    }

    void Applications::closeCategory(const std::string &id) {
        const auto found = std::ranges::find(categories, std::string_view{id}, &CategoryWindow::getCategoryId);
        if (found == categories.end()) {
            return;
        }

        const auto category = *found;
        saveCategoryState(*category);
        categories.erase(found);

        category->close();
    }

    WindowState Applications::getCategoryState(const CategoryWindow &category) const {
        return {
            .rect = category.getRect(),
            .listView = category.isListView(),
            .zoom = category.getZoom(),
            .showHiddenFiles = category.showsHiddenFiles(),
            .scrollPosition = category.getScrollPosition(),
        };
    }

    void Applications::saveCategoryState(const CategoryWindow &category) const {
        windowStates.save(
            {std::string{SESSION_KIND}, std::string{category.getCategoryId()}},
            getCategoryState(category));
    }

    std::shared_ptr<ui::Window> Applications::restore(const SessionWindow &entry) {
        return openCategory(entry.identity.key, entry.state);
    }

    void Applications::appendSession(
        std::vector<SessionWindow> &session,
        const std::shared_ptr<ui::Window> &focused) const {
        for (const auto &category : categories) {
            const WindowStateKey key{std::string{SESSION_KIND}, std::string{category->getCategoryId()}};
            const auto state = getCategoryState(*category);
            windowStates.save(key, state);
            session.push_back({key, {}, state, category == focused});
        }
    }
}
