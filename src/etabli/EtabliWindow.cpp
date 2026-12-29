module etabli.app.window;

import std;
import etabli.app.desktop_window;
import etabli.app.desktop_bar;
import etabli.app.desktop_date_format;
import etabli.app.desktop_settings_home_window;
import etabli.app.desktop_settings_window;
import etabli.app.settings_home_window;
import etabli.app.keymap_window;
import etabli.app.keymap;
import etabli.app.directory_window;
import etabli.app.trash_window;
import etabli.app.file_operations;
import etabli.app.storage_devices;
import etabli.app.window_state_store;
import etabli.main_loop;
import etabli.signal_manager;
import etabli.event_subscriptions;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.json;
import etabli.preferences_store;
import etabli.native_window;
import etabli.resources.unique;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.icon;
import etabli.ui.panel;
import etabli.utils;
import etabli.window_event;
import etabli.app.category_window;
import etabli.ui.desktop_icon;
import etabli.app.events;
import etabli.app.theme;
import etabli.app.tool_catalog;

namespace etabli {
    EtabliWindow::EtabliWindow(
        const NativeWindowConfiguration &configuration,
        const ToolCatalog &catalog,
        const theme::Theme &appearance)
        : catalog{catalog},
          appearance{appearance},
          window{configuration} {
        window.setUiDefaultStyle(appearance.createStyle());
        window.setUiDefaultFontScale(appearance.getFontScale());
        if (const auto threshold = appearance.getFontSdfThreshold()) {
            window.setUiDefaultFontSdfThreshold(*threshold);
        }
        window.setUiDefaultFontSdfEdgeWidth(appearance.getFontSdfEdgeWidth());
        desktop = window.addUiWindow(std::make_shared<DesktopWindow>(RECT_FULLSCREEN));
        const auto desktopState = windowStates.load({"desktop_settings", ""});
        desktop->create<DesktopBar>(
            appearance.getStatusBarResource(),
            ui::Alignment::TOP,
            appearance,
            desktopState ? desktopState->desktopDateFormat : defaultDesktopDateFormat(),
            desktopState ? desktopState->desktopTimeFormat : std::string{defaultDesktopTimeFormat});

        disks = getStorageDevices();
        homeDirectory = getHomeDirectory();
        createDesktopIcons();
        window.activateUiWindow(desktop);
        loadApplicationFavorites();
        subscriptions.subscribe(SET_APPLICATION_FAVORITE, [this](const auto &event) {
            setApplicationFavorite(event.payload);
        });
        subscriptions.subscribe(OPEN_CATEGORY, [this](const auto &event) { openCategory(event.payload); });
        subscriptions.subscribe(OPEN_DIRECTORY, [this](const auto &event) { openDirectory(event.payload); });
        subscriptions.subscribe(OPEN_TRASH, [this](const auto &) { openTrash(); });
        subscriptions.subscribe(OPEN_SETTINGS, [this](const auto &) { openSettings(); });
        subscriptions.subscribe(OPEN_KEYMAP, [this](const auto &) { openKeymap(); });
        subscriptions.subscribe(OPEN_DESKTOP_SETTINGS, [this](const auto &) { openDesktopSettings(); });
        subscriptions.subscribe(OPEN_DATE_TIME_SETTINGS, [this](const auto &) { openDateTimeSettings(); });
        subscriptions.subscribe(KeyEvent::GLOBAL_SHORTCUT, [this](const auto &signal) {
            const auto &input = signal.payload;
            if (input.windowId != window.id || input.handled) {
                return;
            }
            if (capturedKeys.contains(input.key.code) || (keymapSettings && keymapSettings->capture(input.key))) {
                capturedKeys.insert(input.key.code);
                input.handled = true;
                return;
            }

            const auto focused = window.getUiFocusedWindow();
            if (!focused) {
                return;
            }
            if (const auto directory = std::dynamic_pointer_cast<DirectoryWindow>(focused);
                directory && directory->handleInputShortcut(input.key)) {
                input.handled = true;
                return;
            }
            const auto &keymap = Keymap::instance();
            if (const auto floating = std::dynamic_pointer_cast<ui::FloatingWindow>(focused);
                floating && keymap.match(ShortcutContext::WINDOWS, input.key) == ShortcutCommand::CLOSE_WINDOW) {
                capturedKeys.insert(input.key.code);
                floating->requestClose();
                input.handled = true;
                return;
            }

            const auto &control = focused->getFocusedWidget();
            if (!control || !control->isEnabled() || !control->isVisible() ||
                keymap.match(ShortcutContext::CONTROLS, input.key) != ShortcutCommand::ACTIVATE_CONTROL) {
                return;
            }
            if (const auto button = std::dynamic_pointer_cast<ui::Button>(control)) {
                ctx().events.push(ui::UIEvent::OnClick, ui::UIEventClick{}, button->id);
                input.handled = true;
            } else if (const auto icon = std::dynamic_pointer_cast<ui::DesktopIcon>(control)) {
                ctx().events.push(ui::DesktopIcon::ACTIVATED, icon->id);
                input.handled = true;
            }
        });
        subscriptions.subscribe(KeyEvent::KEY_RELEASED, [this](const auto &event) {
            if (event.windowId == window.id) {
                capturedKeys.erase(event.payload.code);
            }
        });
        subscriptions.subscribe(MainLoop::BEFORE_WINDOW_CLOSE, [this](const auto &event) {
            if (event.payload == &window) {
                saveWindowSession();
            }
        });
        subscriptions.subscribe(MainLoop::QUIT, [this](const auto &) {
            if (window.isOpen()) {
                saveWindowSession();
            }
        });
        restoreWindowSession();
    }

    void EtabliWindow::loadApplicationFavorites() {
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

    void EtabliWindow::setApplicationFavorite(const ApplicationFavoriteRequest &request) {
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

    void EtabliWindow::createDesktopIcons() {
        const auto &layout = appearance.getLayout();
        const auto surface = desktop->create<ui::Panel>(ui::Alignment::FILL);
        surface->setDrawBackground(false);
        const auto iconDirectory = getResourceDirectory() / "icons";
        Point2D nextPosition{layout.desktopPadding, layout.desktopPadding};
        const auto addIcon = [&](const std::string &key, const std::string &title, const char *glyph, auto action) {
            const auto &size = layout.desktopIconSize;
            if (nextPosition.x > layout.desktopPadding &&
                nextPosition.x + size.width + layout.desktopPadding > surface->getWidth()) {
                nextPosition.x = layout.desktopPadding;
                nextPosition.y += size.height + layout.desktopPadding;
            }
            const auto position = std::make_shared<Point2D>(
                windowStates.loadDesktopIconPosition(key).value_or(nextPosition));
            nextPosition.x += size.width + layout.desktopPadding;

            const auto icon = surface->create<ui::DesktopIcon>(
                appearance.getDesktopIconResource(),
                ui::Alignment::NONE,
                layout.desktopPadding / 2.0f);
            static_cast<DesktopWindow &>(*desktop).addNavigationIcon(icon);
            icon->setSize(size.width, size.height);
            const auto placeIcon = [position, weak = std::weak_ptr{icon}] {
                if (const auto widget = weak.lock()) {
                    const auto &area = widget->getParent()->getRect();
                    const auto &rect = widget->getRect();
                    const auto x = std::clamp(position->x, 0.0f, std::max(0.0f, area.width - rect.width));
                    const auto y = std::clamp(position->y, 0.0f, std::max(0.0f, area.height - rect.height));
                    widget->setPos(area.x + x, area.y + area.height - rect.height - y);
                }
            };
            placeIcon();
            icon->subscribe(
                ui::UIEvent::OnResize,
                surface->id,
                [placeIcon, surface = std::weak_ptr{surface}, previousArea = surface->getRect()](const auto &) mutable {
                    if (const auto panel = surface.lock(); panel && panel->getRect() != previousArea) {
                        previousArea = panel->getRect();
                        placeIcon();
                    }
                });
            icon->subscribe(
                ui::DesktopIcon::POSITION_COMMITTED,
                icon->id,
                [this, key, position, weak = std::weak_ptr{icon}](const auto &) {
                    if (const auto widget = weak.lock()) {
                        const auto &area = widget->getParent()->getRect();
                        const auto &rect = widget->getRect();
                        *position = {rect.x - area.x, area.y + area.height - rect.height - rect.y};
                        windowStates.saveDesktopIconPosition(key, *position);
                    }
                });
            icon->setDefaultKeyboardActivationEnabled(false);
            icon->setPadding(layout.iconPadding);
            icon->setContent(title, (iconDirectory / glyph).string(), appearance.getGlyphResource());
            icon->subscribe(ui::DesktopIcon::ACTIVATED, icon->id, [action](const auto &) { action(); });
            return icon;
        };

        for (const auto &disk : disks) {
            const auto title = std::format("{} {}", _T("etabli_disk"), disk.name);
            const auto key = "disk/" + disk.name;
            addIcon(key, title, "etabli-disk.svg", [request = DirectoryRequest{key, title, disk.volumes}] {
                ctx().events.push(OPEN_DIRECTORY, request);
            });
        }
        const auto homeTitle = _T("etabli_home");
        const auto home = addIcon(
            "home",
            homeTitle,
            "etabli-folder.svg",
            [request = DirectoryRequest{"home", homeTitle, {homeDirectory}}] {
                ctx().events.push(OPEN_DIRECTORY, request);
            });
        home->setEnabled(!homeDirectory.empty());
        addIcon("applications", _T("etabli_applications"), "etabli-applications.svg", [] {
            ctx().events.push(OPEN_CATEGORY, std::string{});
        });
        addIcon("settings", _T("etabli_settings"), appearance.getSettingsIcon(), [] {
            ctx().events.push(OPEN_SETTINGS);
        });
        addIcon("trash", _T("etabli_trash_window"), "etabli-trash.svg", [] { ctx().events.push(OPEN_TRASH); });
    }

    void EtabliWindow::openTrash(std::optional<WindowState> restoredState) {
        if (!trash) {
            const auto saved = restoredState ? restoredState : windowStates.load({"trash", ""});
            trash = std::make_shared<TrashWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                appearance,
                windowStates,
                saved);
            trash->setDefaultKeyboardCloseEnabled(false);
            window.addUiWindow(trash);
            if (saved) {
                trash->setScrollPosition(saved->scrollPosition);
            }
            trash->subscribe(ui::UIEvent::OnClose, trash->id, [this](const auto &) {
                trash->saveState();
                const auto closing = std::exchange(trash, {});
                closing->close();
            });
        } else {
            trash->refresh();
        }
        window.activateUiWindow(trash);
    }

    void EtabliWindow::openSettings(std::optional<WindowState> restoredState) {
        if (!settings) {
            const auto saved = restoredState ? restoredState : windowStates.load({"settings", ""});
            settings = std::make_shared<SettingsHomeWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                saved && saved->listView,
                saved ? saved->zoom : 1.0f,
                saved && saved->showHiddenFiles,
                appearance);
            settings->setDefaultKeyboardCloseEnabled(false);
            window.addUiWindow(settings);
            if (saved) {
                settings->setScrollPosition(saved->scrollPosition);
            }
            settings->subscribe(ui::UIEvent::OnClose, settings->id, [this](const auto &) {
                windowStates.save({"settings", ""}, getSettingsWindowState());
                const auto closing = std::exchange(settings, {});
                closing->close();
            });
            const auto save = [this](const auto &) { windowStates.save({"settings", ""}, getSettingsWindowState()); };
            settings->subscribe(ui::FloatingWindow::OnGeometryCommitted, settings->id, save);
            settings->subscribe(SETTINGS_VIEW_CHANGED, settings->id, save);
        }
        window.activateUiWindow(settings);
    }

    void EtabliWindow::openKeymap(std::optional<WindowState> restoredState) {
        if (!keymapSettings) {
            const auto saved = restoredState ? restoredState : windowStates.load({"keymap", ""});
            keymapSettings = std::make_shared<KeymapWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                saved ? saved->selection : std::string{},
                appearance);
            window.addUiWindow(keymapSettings);
            keymapSettings->subscribe(ui::UIEvent::OnClose, keymapSettings->id, [this](const auto &) {
                windowStates.save({"keymap", ""}, getKeymapWindowState());
                const auto closing = std::exchange(keymapSettings, {});
                closing->close();
            });
            keymapSettings->subscribe(
                ui::FloatingWindow::OnGeometryCommitted,
                keymapSettings->id,
                [this](const auto &) { windowStates.save({"keymap", ""}, getKeymapWindowState()); });
        }
        window.activateUiWindow(keymapSettings);
        if (!keymapSettings->getFocusedWidget()) {
            keymapSettings->focusNextWidget();
        }
    }

    void EtabliWindow::openDesktopSettings(std::optional<WindowState> restoredState) {
        if (!desktopSettingsHome) {
            const WindowStateKey key{"desktop_settings_home", ""};
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            desktopSettingsHome = std::make_shared<DesktopSettingsHomeWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                saved && saved->listView,
                saved ? saved->zoom : 1.0f,
                saved && saved->showHiddenFiles,
                appearance);
            desktopSettingsHome->setDefaultKeyboardCloseEnabled(false);
            window.addUiWindow(desktopSettingsHome);
            if (saved) {
                desktopSettingsHome->setScrollPosition(saved->scrollPosition);
            }

            const auto save = [this, key](const auto &) { windowStates.save(key, getDesktopSettingsHomeState()); };
            desktopSettingsHome->subscribe(ui::FloatingWindow::OnGeometryCommitted, desktopSettingsHome->id, save);
            desktopSettingsHome->subscribe(SETTINGS_VIEW_CHANGED, desktopSettingsHome->id, save);
            desktopSettingsHome->subscribe(
                ui::UIEvent::OnClose,
                desktopSettingsHome->id,
                [this, save](const auto &event) {
                    save(event);
                    const auto closing = std::exchange(desktopSettingsHome, {});
                    closing->close();
                });
        }
        window.activateUiWindow(desktopSettingsHome);
    }

    WindowState EtabliWindow::getDesktopSettingsHomeState() const {
        return {
            .rect = desktopSettingsHome->getRect(),
            .listView = desktopSettingsHome->isListView(),
            .zoom = desktopSettingsHome->getZoom(),
            .showHiddenFiles = desktopSettingsHome->showsHiddenFiles(),
            .scrollPosition = desktopSettingsHome->getScrollPosition(),
        };
    }

    void EtabliWindow::openDateTimeSettings(std::optional<WindowState> restoredState) {
        if (!dateTimeSettings) {
            const WindowStateKey key{"desktop_settings", ""};
            const auto saved = windowStates.load(key);
            const auto &geometry = restoredState ? restoredState : saved;
            const auto &preferences = saved ? saved : restoredState;
            dateTimeSettings = std::make_shared<DesktopSettingsWindow>(
                getWorkspace(),
                getInitialWindowRect(geometry),
                preferences ? preferences->desktopDateFormat : defaultDesktopDateFormat(),
                preferences ? preferences->desktopTimeFormat : std::string{defaultDesktopTimeFormat},
                appearance);
            window.addUiWindow(dateTimeSettings);
            const auto save = [this, key](const auto &) { windowStates.save(key, getDateTimeSettingsWindowState()); };
            dateTimeSettings->subscribe(ui::FloatingWindow::OnGeometryCommitted, dateTimeSettings->id, save);
            dateTimeSettings->subscribe(DESKTOP_DATE_FORMAT_CHANGED, save);
            dateTimeSettings->subscribe(DESKTOP_TIME_FORMAT_CHANGED, save);
            dateTimeSettings->subscribe(ui::UIEvent::OnClose, dateTimeSettings->id, [this, save](const auto &event) {
                save(event);
                const auto closing = std::exchange(dateTimeSettings, {});
                closing->close();
            });
        }
        window.activateUiWindow(dateTimeSettings);
    }

    WindowState EtabliWindow::getDateTimeSettingsWindowState() const {
        return {
            .rect = dateTimeSettings->getRect(),
            .desktopDateFormat = dateTimeSettings->getDateFormat(),
            .desktopTimeFormat = dateTimeSettings->getTimeFormat(),
        };
    }

    WindowState EtabliWindow::getSettingsWindowState() const {
        return {
            .rect = settings->getRect(),
            .listView = settings->isListView(),
            .zoom = settings->getZoom(),
            .showHiddenFiles = settings->showsHiddenFiles(),
            .scrollPosition = settings->getScrollPosition(),
        };
    }

    WindowState EtabliWindow::getKeymapWindowState() const {
        return {.rect = keymapSettings->getRect(), .selection = keymapSettings->getSelection()};
    }

    Rect EtabliWindow::getWorkspace() const {
        return {0.0f, 0.0f, desktop->getWidth(), desktop->getHeight() - appearance.getLayout().statusBarHeight};
    }

    Rect EtabliWindow::getInitialWindowRect(const std::optional<WindowState> &saved) const {
        if (saved) {
            return saved->rect;
        }

        const auto &layout = appearance.getLayout();
        const auto windowCount = categories.size() + directories.size() +
                                 static_cast<std::size_t>(settings != nullptr) +
                                 static_cast<std::size_t>(keymapSettings != nullptr) +
                                 static_cast<std::size_t>(desktopSettingsHome != nullptr) +
                                 static_cast<std::size_t>(dateTimeSettings != nullptr);
        const auto offset = static_cast<float>(windowCount) * layout.categoryCascadeOffset;
        auto rect = layout.categoryInitialRect;
        rect.x += offset;
        rect.y -= offset;
        return rect;
    }

    void EtabliWindow::openDirectory(
        const DirectoryRequest &request,
        std::optional<WindowState> restoredState) {
        const auto existing = directories.find(request.id);
        if (existing != directories.end()) {
            window.activateUiWindow(existing->second);
            return;
        }

        if (!restoredState && request.parentState && request.roots.size() == 1) {
            const auto targetKey = WindowStateStore::directoryKey(request.roots.front()).key;
            for (const auto &directory : directories | std::views::values) {
                const auto current = directory->getCurrentDirectory();
                if (current && !current->empty() && WindowStateStore::directoryKey(*current).key == targetKey) {
                    window.activateUiWindow(directory);
                    return;
                }
            }
        }

        const WindowStateKey locationKey{"location", request.id};
        const auto stateKey = request.roots.size() == 1 ? WindowStateStore::directoryKey(request.roots.front())
                                                        : locationKey;
        const auto saved = restoredState ? restoredState : windowStates.load(stateKey);
        auto rect = getInitialWindowRect(saved);
        auto initialState = restoredState;
        if (const auto &parent = request.parentState; !saved && parent) {
            rect.width = parent->rect.width;
            rect.height = parent->rect.height;
            initialState = WindowState{rect, parent->listView, parent->zoom, parent->showHiddenFiles};
        }
        const auto directory = std::make_shared<DirectoryWindow>(
            request.title,
            request.roots,
            getWorkspace(),
            rect,
            appearance,
            clipboard,
            windowStates,
            locationKey,
            request.initialDirectory,
            initialState);
        directories.emplace(request.id, directory);
        directory->setDefaultKeyboardCloseEnabled(false);
        window.addUiWindow(directory);
        directory->subscribe(
            ui::UIEvent::OnGotFocus,
            directory->id,
            [this, weak = std::weak_ptr{directory}](const auto &) {
                if (const auto focused = weak.lock(); focused && focused->hasWindowFocus()) {
                    window.activateUiWindow(focused);
                }
            });
        directory->subscribe(ui::UIEvent::OnClose, directory->id, [this, id = request.id](const auto &) {
            const auto found = directories.find(id);
            if (found != directories.end()) {
                const auto closing = found->second;
                closing->saveState();
                directories.erase(found);
                closing->close();
            }
        });
        window.activateUiWindow(directory);
    }

    void EtabliWindow::openCategory(
        const std::string &id,
        std::optional<WindowState> restoredState) {
        const auto open = std::ranges::find(categories, std::string_view{id}, &CategoryWindow::getCategoryId);
        if (open != categories.end()) {
            activateCategory(id);
            return;
        }

        const DesktopEntry applications{
            .kind = DesktopEntryKind::CATEGORY,
            .label = "etabli_applications",
        };
        const auto *entry = id.empty() ? &applications : catalog.find(DesktopEntryKind::CATEGORY, id);
        if (!entry) {
            return;
        }

        const auto saved = restoredState ? restoredState : windowStates.load({"category", id});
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
        window.addUiWindow(category);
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
        window.activateUiWindow(category);
    }

    void EtabliWindow::activateCategory(std::string_view id) {
        const auto category = std::ranges::find(categories, std::string_view{id}, &CategoryWindow::getCategoryId);
        if (category != categories.end()) {
            window.activateUiWindow(*category);
            categories.splice(categories.end(), categories, category);
        }
    }

    void EtabliWindow::closeCategory(const std::string &id) {
        const auto found = std::ranges::find(categories, std::string_view{id}, &CategoryWindow::getCategoryId);
        if (found == categories.end()) {
            return;
        }

        const auto category = *found;
        saveCategoryState(*category);
        categories.erase(found);

        category->close();
    }

    void EtabliWindow::saveCategoryState(const CategoryWindow &category) const {
        windowStates.save(
            {"category", std::string{category.getCategoryId()}},
            {
                .rect = category.getRect(),
                .listView = category.isListView(),
                .zoom = category.getZoom(),
                .showHiddenFiles = category.showsHiddenFiles(),
                .scrollPosition = category.getScrollPosition(),
            });
    }

    void EtabliWindow::restoreWindowSession() {
        std::shared_ptr<ui::Window> focused;
        for (const auto &entry : windowStates.loadSession()) {
            const auto &id = entry.identity.key;
            if (entry.identity.kind == "settings") {
                openSettings(entry.state);
                if (entry.focused) {
                    focused = settings;
                }
            } else if (entry.identity.kind == "trash") {
                openTrash(entry.state);
                if (entry.focused) {
                    focused = trash;
                }
            } else if (entry.identity.kind == "keymap") {
                openKeymap(entry.state);
                if (entry.focused) {
                    focused = keymapSettings;
                }
            } else if (entry.identity.kind == "desktop_settings_home") {
                openDesktopSettings(entry.state);
                if (entry.focused) {
                    focused = desktopSettingsHome;
                }
            } else if (entry.identity.kind == "desktop_settings") {
                openDateTimeSettings(entry.state);
                if (entry.focused) {
                    focused = dateTimeSettings;
                }
            } else if (entry.identity.kind == "category") {
                openCategory(id, entry.state);
                if (entry.focused) {
                    const auto category = std::ranges::find(
                        categories,
                        std::string_view{id},
                        &CategoryWindow::getCategoryId);
                    if (category != categories.end()) {
                        focused = *category;
                    }
                }
            } else if (entry.identity.kind == "location") {
                std::filesystem::path directory;
                try {
                    directory = std::filesystem::path{entry.directory};
                } catch (const std::filesystem::filesystem_error &) {
                    continue;
                }
                std::error_code error;
                if (!directory.empty() &&
                    (!directory.is_absolute() || !std::filesystem::is_directory(directory, error))) {
                    continue;
                }
                if (id == "home" && !homeDirectory.empty() && !directory.empty()) {
                    openDirectory({id, _T("etabli_home"), {homeDirectory}, std::move(directory)}, entry.state);
                } else if (id.starts_with("directory/") && !directory.empty()) {
                    const auto rootKey = std::string_view{id}.substr(std::string_view{"directory/"}.size());
                    const auto root = std::filesystem::path{std::u8string{rootKey.begin(), rootKey.end()}};
                    const auto name = root.filename();
                    openDirectory(
                        {id, fileDisplayName(name.empty() ? root : name), {root}, std::move(directory)},
                        entry.state);
                } else if (id.starts_with("disk/")) {
                    const auto disk = std::ranges::find(disks, std::string_view{id}.substr(5), &StorageDevice::name);
                    if (disk != disks.end()) {
                        const auto title = std::format("{} {}", _T("etabli_disk"), disk->name);
                        openDirectory({id, title, disk->volumes, std::move(directory)}, entry.state);
                    }
                }
                if (entry.focused) {
                    const auto restored = directories.find(id);
                    if (restored != directories.end()) {
                        focused = restored->second;
                    }
                }
            }
        }
        if (focused) {
            window.activateUiWindow(focused);
        }
    }

    void EtabliWindow::saveWindowSession() const {
        const auto focused = window.getUiFocusedWindow();
        std::vector<SessionWindow> session;
        session.reserve(categories.size() + directories.size());
        for (const auto &[id, directory] : directories) {
            directory->saveState();
            if (const auto path = directory->getCurrentDirectory()) {
                session.push_back({
                    {"location", id},
                    path->generic_u8string(),
                    {
                        .rect = directory->getRect(),
                        .listView = directory->isListView(),
                        .zoom = directory->getZoom(),
                        .showHiddenFiles = directory->showsHiddenFiles(),
                        .scrollPosition = directory->getScrollPosition(),
                    },
                    directory == focused,
                });
            }
        }
        for (const auto &category : categories) {
            saveCategoryState(*category);
            session.push_back({
                {"category", std::string{category->getCategoryId()}},
                {},
                {
                    .rect = category->getRect(),
                    .listView = category->isListView(),
                    .zoom = category->getZoom(),
                    .showHiddenFiles = category->showsHiddenFiles(),
                    .scrollPosition = category->getScrollPosition(),
                },
                category == focused,
            });
        }
        if (settings) {
            const auto state = getSettingsWindowState();
            windowStates.save({"settings", ""}, state);
            session.push_back({{"settings", ""}, {}, state, settings == focused});
        }
        if (keymapSettings) {
            const auto state = getKeymapWindowState();
            windowStates.save({"keymap", ""}, state);
            session.push_back({{"keymap", ""}, {}, state, keymapSettings == focused});
        }
        if (desktopSettingsHome) {
            const auto state = getDesktopSettingsHomeState();
            windowStates.save({"desktop_settings_home", ""}, state);
            session.push_back({{"desktop_settings_home", ""}, {}, state, desktopSettingsHome == focused});
        }
        if (dateTimeSettings) {
            const auto state = getDateTimeSettingsWindowState();
            windowStates.save({"desktop_settings", ""}, state);
            session.push_back({{"desktop_settings", ""}, {}, state, dateTimeSettings == focused});
        }
        if (trash) {
            trash->saveState();
            session.push_back({{"trash", ""}, {}, trash->getState(), trash == focused});
        }
        windowStates.saveSession(session);
    }
}
