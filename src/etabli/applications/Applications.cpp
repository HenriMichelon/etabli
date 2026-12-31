module etabli.app.applications;

import std;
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
import etabli.main_loop;
import etabli.native_window;
import etabli.json;
import etabli.app.session_windows;
import etabli.preferences_store;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.window_event;

namespace etabli {
    Applications::Applications(
        SessionWindows &windows,
        const WindowStateStore &windowStates,
        const theme::Theme &appearance,
        std::function<Rect()> getWorkspace,
        std::function<Rect(const std::optional<WindowState> &)> getInitialWindowRect)
        : windows{windows},
          windowStates{windowStates},
          appearance{appearance},
          getWorkspace{std::move(getWorkspace)},
          getInitialWindowRect{std::move(getInitialWindowRect)} {
        updateCatalogWatchers();
        loadApplicationFavorites();
        subscriptions.subscribe(SET_APPLICATION_FAVORITE, [this](const auto &event) {
            setApplicationFavorite(event.payload);
        });
        subscriptions.subscribe(OPEN_CATEGORY, [this](const auto &event) {
            const auto &request = event.payload;
            openCategory(request.id, {}, request.source ? this->windows.find(*request.source) : nullptr);
        });
        subscriptions.subscribe(LAUNCH_TOOL, [this](const auto &event) { launch(event.payload); });
        subscriptions.subscribe(SHOW_WAIT_CURSOR, [this](const auto &) { showWaitCursor(); });
        subscriptions.subscribe(MainLoop::PROCESS, [this](const auto &) {
            refreshCatalog();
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
                std::clog << error.what() << '\n';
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
                               return !relative.empty() && relative.begin()->string() == change.path;
                           });
                       });
        }
        if (!changed) {
            return;
        }
        try {
            updateCatalogWatchers();
            catalog = ToolCatalog{};
            for (const auto &category : categories) {
                category->refreshCatalog();
            }
        } catch (const std::exception &error) {
            std::clog << error.what() << '\n';
        }
    }

    void Applications::loadApplicationFavorites() {
        try {
            const auto document = favoritePreferences.load();
            const auto favorites = document.getRoot()["favorites"];
            if (!favorites.isArray()) {
                return;
            }
            for (std::size_t index = 0; index < favorites.getSize(); ++index) {
                auto id = favorites[index].getString();
                if (!id.empty() && !std::ranges::contains(applicationFavorites, id)) {
                    applicationFavorites.push_back(std::move(id));
                }
            }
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
            const JsonDocument document;
            const auto favorites = document.getRoot().setArray("favorites");
            for (const auto &id : updated) {
                favorites.add(id);
            }
            favoritePreferences.save(document);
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

    void Applications::launch(const std::string &id) {
        const auto *entry = catalog.find(DesktopEntryKind::TOOL, id);
        if (!entry) {
            clearWaitCursor();
            ctx().events.push(TOOL_LAUNCH_FAILED, {id, {}});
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
        windows.setMouseCursorOverride(MouseCursor::wait);
        try {
            catalog.launch(*entry);
        } catch (const std::exception &error) {
            clearWaitCursor();
            ctx().events.push(TOOL_LAUNCH_FAILED, {entry->label, error.what()});
            return;
        }
        showWaitCursor();
        ctx().events.push(TOOL_LAUNCHED);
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
        NativeWindow *source) {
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
            appearance);
        category->setDefaultKeyboardCloseEnabled(false);
        windows.attach(category, {std::string{SESSION_KIND}, id});
        if (saved) {
            category->setScrollPosition(saved->scrollPosition);
        }
        category->subscribe(
            ui::UIEvent::OnGotFocus,
            category->id,
            [this, weak = std::weak_ptr{category}](const auto &) {
                if (const auto focused = weak.lock(); focused && focused->hasWindowFocus()) {
                    activateCategory(focused->getCategoryId());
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
