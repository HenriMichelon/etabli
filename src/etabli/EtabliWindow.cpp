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

module etabli.app.window;

#ifdef __linux__
import etabli.app.file_chooser_portal;
#endif

import std;
import etabli.resources.image;
#ifdef _WIN32
import vireo;
import etabli.platform.win32.shell_icon;
import etabli.resources.image_manager;
#endif
import etabli.app.applications.tool_catalog;
import etabli.app.calendar_window;
import etabli.app.log_window;
import etabli.app.terminal_window;
import etabli.app.launcher_editor;
import etabli.app.launcher_file;
import etabli.web_link;
import etabli.app.desktop_shortcut;
import etabli.app.folder_icons;
#ifdef ETABLI_SESSION_LOCK
import etabli.lock;
#endif
#ifdef ETABLI_POLKIT_AGENT
import etabli.app.authentication_agent;
import etabli.app.authentication_dialog;
#endif
import etabli.app.applications;
import etabli.ui.tooltip;
import etabli.app.applications.events;
import etabli.app.desktop_window;
import etabli.directory_watcher;
import etabli.app.desktop_bar;
import etabli.app.desktop_bar_item;
import etabli.app.desktop_bar_settings_window;
import etabli.app.display_settings_window;
import etabli.app.input_settings_window;
import etabli.app.desktop_date_format;
import etabli.app.desktop_settings_home_window;
import etabli.app.hardware_settings_home_window;
import etabli.app.power_settings_window;
import etabli.app.lock_screen_settings_window;
import etabli.app.etabli_settings_window;
import etabli.app.default_applications_window;
import etabli.app.desktop_settings_window;
import etabli.app.logout_dialog;
import etabli.app.session_actions;
import etabli.app.session_windows;
import etabli.app.global_shortcuts;
#ifdef _WIN32
import etabli.window_manager;
#endif
import etabli.screenshot.capture;
import etabli.screenshot.selection_window;
import etabli.screenshot.window;
#ifdef ETABLI_SCREENSHOT_WAYLAND
import etabli.screenshot.wayland;
#endif
import etabli.ui.key_chord;
import etabli.app.session_actions_settings_window;
import etabli.app.workbench_window;
import etabli.app.settings_home_window;
import etabli.app.keymap_window;
import etabli.app.keymap;
import etabli.app.default_application_window;
import etabli.app.directory_window;
import etabli.app.thumbnail_cache;
import etabli.app.trash_window;
import etabli.app.file_operations;
import etabli.app.storage_devices;
import etabli.app.preferences;
import etabli.app.volumes_settings_window;
import etabli.ui.menu;
import etabli.app.window_state_store;
import etabli.main_loop;
import etabli.platform.wayland.display_settings;
import etabli.signal_manager;
import etabli.event_subscriptions;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.confirm_dialog;
import etabli.ui.core;
import etabli.ui.calendar;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.icon;
import etabli.ui.panel;
import etabli.utils;
import etabli.window_event;
import etabli.window_handles;
import etabli.window_backend;
import etabli.ui.desktop_icon;
import etabli.app.events;
import etabli.app.theme;

namespace etabli {
    namespace {
        std::string_view directoryOrigin(std::string_view id) {
            if (id.starts_with("instance/")) {
                id.remove_prefix(std::string_view{"instance/"}.size());
                const auto separator = id.find('/');
                return separator == std::string_view::npos ? std::string_view{} : id.substr(separator + 1);
            }
            return id;
        }

        auto runSessionTask(auto operation) {
            std::packaged_task<std::invoke_result_t<decltype(operation)>()> task{std::move(operation)};
            auto future = task.get_future();
            std::thread{std::move(task)}.detach();
            return future;
        }
    }

    template <class Window>
    void EtabliWindow::openIdleSettings(
        std::shared_ptr<Window> &settings,
        const WindowStateKey &key,
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        if (sessionMode != SessionMode::LOGIN) {
            return;
        }
        if (!settings) {
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            settings = std::make_shared<Window>(getWorkspace(), getInitialWindowRect(saved), appearance);
            sessionWindows.attach(settings, key, {}, {}, source);
            const auto save = [this, key, &settings](const auto &) {
                windowStates.save(key, {.rect = settings->getRect()});
            };
            settings->subscribe(ui::FloatingWindow::OnGeometryCommitted, settings->id, save);
            settings->subscribe(ui::UIEvent::OnClose, settings->id, [&settings, save](const auto &event) {
                save(event);
                const auto closing = std::exchange(settings, {});
                closing->close();
            });
        }
        sessionWindows.activate(settings);
    }

    EtabliWindow::EtabliWindow(
        const NativeWindowConfiguration &configuration,
        const theme::Theme &appearance,
        SessionMode mode)
        : appearance{appearance},
          sessionMode{mode},
          window{configuration},
          sessionWindows{
              window,
              configuration,
              appearance,
              windowStates},
          applications{
              window,
              sessionWindows,
              windowStates,
              appearance,
              tooltips,
              [this] { return getWorkspace(); },
              [this](const auto &saved) { return getInitialWindowRect(saved); }},
          globalShortcuts{
              window.handles().system,
              mode == SessionMode::LOGIN} {
        const auto configureAppearance = [this](NativeWindow &target) {
            target.setUiDefaultStyle(this->appearance.createStyle());
            target.setUiDefaultFontScale(this->appearance.getFontScale());
            if (const auto threshold = this->appearance.getFontSdfThreshold()) {
                target.setUiDefaultFontSdfThreshold(*threshold);
            }
            target.setUiDefaultFontSdfEdgeWidth(this->appearance.getFontSdfEdgeWidth());
        };
        configureAppearance(window);
        if (configuration.role != NativeWindowRole::DESKTOP || window.handles().system != WindowSystem::wayland) {
            window.setUiModifiedDragHandler([](ui::Window &target, MouseButton button, float x, float y) {
                auto *floating = dynamic_cast<ui::FloatingWindow *>(&target);
                return floating && floating->beginAltDrag(button, x, y);
            });
        }
        desktop = window.addUiWindow(std::make_shared<DesktopWindow>(RECT_FULLSCREEN));
#ifdef __linux__
        if (sessionMode == SessionMode::LOGIN) {
            fileChooserPortal = std::make_unique<FileChooserPortal>(configuration, appearance, *desktop);
        }
#endif
        const auto desktopState = windowStates.load({"desktop_settings", ""});
        const auto barState = windowStates.load({"desktop_bar_settings", ""});
        auto barConfiguration = barState ? barState->desktopBar : DesktopBarConfiguration{};
        if (const auto saved = windowStates.load({"session_actions_settings", ""})) {
            barConfiguration.sessionActions = saved->desktopBar.sessionActions;
            saveExternalSession = saved->saveExternalSession;
        } else if (sessionMode == SessionMode::LOGIN) {
            barConfiguration.sessionActions.set(static_cast<std::size_t>(SessionAction::LOGOUT));
        }
        desktopBarPosition = barConfiguration.position;
        auto barRoot = desktop;
        if (configuration.role == NativeWindowRole::DESKTOP && window.handles().system == WindowSystem::wayland) {
            auto barWindowConfiguration = configuration;
            barWindowConfiguration.role = NativeWindowRole::TOP_BAR;
            const auto barHeight = appearance.getLayout().statusBarHeight;
            barWindowConfiguration.size.height = std::max(1, static_cast<int>(std::ceil(barHeight)));
            barWindowConfiguration.rendererConfiguration.canvasHeight = barHeight;
            barWindow = std::make_unique<NativeWindow>(barWindowConfiguration);
            if (desktopBarPosition == DesktopBarPosition::BOTTOM) {
                barWindow->setBarAtBottom(true);
            }
            configureAppearance(*barWindow);
            barRoot = barWindow->createUiWindow({0.0f, 0.0f, VECTOR_2D_SCREEN_SIZE, barHeight});
            barWindow->activateUiWindow(barRoot);
        }
        desktopBar = barRoot->create<DesktopBar>(
            appearance.getStatusBarResource(),
            !barWindow && desktopBarPosition == DesktopBarPosition::BOTTOM ? ui::Alignment::BOTTOM : ui::Alignment::TOP,
            appearance,
            desktopState ? desktopState->desktopDateFormat : defaultDesktopDateFormat(),
            desktopState ? desktopState->desktopTimeFormat : std::string{defaultDesktopTimeFormat},
            barConfiguration,
            sessionMode == SessionMode::NESTED);
        if (sessionMode == SessionMode::LOGIN) {
#ifdef _WIN32
            if (window.handles().system == WindowSystem::win32) {
                windowManager.emplace(window, *desktop);
                updateDesktopWorkArea();
            }
#endif
            SessionActionSelection available;
            available.set(static_cast<std::size_t>(SessionAction::LOGOUT));
            desktopBar->setAvailableSessionActions(available);
            sessionActions = runSessionTask([] { return getAvailableSessionActions(SessionMode::LOGIN); });
        }

        disks = getStorageDevices();
        volumeVisibility = EtabliPreferences{}.getVolumeVisibility();
        homeDirectory = getHomeDirectory();
        shortcutDirectory = desktopShortcutDirectory(homeDirectory);
        if (!shortcutDirectory.empty()) {
            static_cast<DesktopWindow &>(*desktop).setShortcutDropArea([this] { return getWorkspace(); });
            try {
                window.enableUiWebLinkDrops();
            } catch (const std::exception &error) {
                showErrorDialog(_T("etabli_web_link_drop_unavailable"), error.what());
            }
        }
        startDesktopShortcutWatcher();
        createDesktopIcons();
        window.activateUiWindow(desktop);
        subscriptions.subscribe(EXTERNAL_SESSION_RESTORE_INCOMPLETE, [this](const auto &) {
            showErrorDialog(_T("etabli_save_session"), _T("etabli_restore_external_session_incomplete"));
        });
        subscriptions.subscribe(SHOW_ERROR_DIALOG, [this](const auto &event) {
            const auto &request = event.payload;
            if (!request.parent) {
                showErrorDialog(request.title, request.message);
            } else if (const auto parent = request.parent->lock(); parent && parent->isAttached()) {
                showErrorDialog(request.title, request.message, parent.get());
            } else {
                Log::warning(request.title, " ", request.message);
            }
        });
        subscriptions.subscribe(TOOL_LAUNCH_FAILED, [this](const auto &event) {
            const auto &failure = event.payload;
            auto message = _T(failure.label);
            if (!failure.reason.empty()) {
                message += " — " + failure.reason;
            }
            showErrorDialog(_T("etabli_launch_failed"), message);
        });
        subscriptions.subscribe(APPLICATION_FAVORITES_SAVE_FAILED, [this](const auto &event) {
            showErrorDialog(_T("etabli_favorites_save_failed"), event.payload);
        });
        subscriptions.subscribe(LANGUAGE_CHANGE_FAILED, [this](const auto &) {
            showErrorDialog(_T("etabli_language_settings"), _T("etabli_language_change_error"));
        });
        subscriptions.subscribe(OPEN_LAUNCHER_EDITOR, [this](const auto &event) { openLauncherEditor(event.payload); });
        subscriptions.subscribe(CREATE_DESKTOP_SHORTCUTS, [this](const auto &event) {
            createDesktopShortcuts(event.payload);
        });
        subscriptions.subscribe(OPEN_DIRECTORY, [this](const auto &event) { openDirectory(event.payload); });
        subscriptions.subscribe(OPEN_DEFAULT_APPLICATION, [this](const auto &event) {
            const auto &request = event.payload;
            const auto filename = fileDisplayName(request.file.filename());
            try {
                auto associations = readFileAssociations(request.file);
                const auto &key = DefaultApplicationWindow::STATE_KEY;
                const auto settingsWindow = std::make_shared<DefaultApplicationWindow>(
                    filename,
                    std::move(associations),
                    getWorkspace(),
                    this->appearance,
                    windowStates,
                    windowStates.load(key));
                sessionWindows.attach(settingsWindow, key);
                sessionWindows.activate(settingsWindow, sessionWindows.find(request.sourceWindowId));
            } catch (const std::exception &error) {
                showErrorDialog(_T("etabli_default_application_failed"), filename + " — " + error.what());
            }
        });
        subscriptions.subscribe(OPEN_TRASH, [this](const auto &) { openTrash(); });
        subscriptions.subscribe(OPEN_DEFAULT_APPLICATIONS_SETTINGS, [this](const auto &event) {
            openDefaultApplications({}, event.payload);
        });
        subscriptions.subscribe(OPEN_SETTINGS, [this](const auto &) { openSettings(); });
        subscriptions.subscribe(OPEN_KEYMAP, [this](const auto &event) { openKeymap({}, event.payload); });
        subscriptions.subscribe(OPEN_CALENDAR, [this](const auto &) { openCalendar(); });
        subscriptions.subscribe(OPEN_LOG, [this](const auto &) { openLog(); });
        subscriptions.subscribe(OPEN_TERMINAL, [this](const auto &) { openTerminal(); });
        subscriptions.subscribe(OPEN_SCREENSHOT, [this](const auto &) { openScreenshot(); });
        subscriptions.subscribe(OPEN_DESKTOP_SETTINGS, [this](const auto &event) {
            openDesktopSettings({}, event.payload);
        });
        subscriptions.subscribe(OPEN_ETABLI_SETTINGS, [this](const auto &event) {
            openEtabliSettings({}, event.payload);
        });
        subscriptions.subscribe(OPEN_DISPLAY_SETTINGS, [this](const auto &event) {
            openDisplaySettings({}, event.payload);
        });
        subscriptions.subscribe(OPEN_INPUT_SETTINGS, [this](const auto &event) {
            openInputSettings({}, event.payload);
        });
        subscriptions.subscribe(OPEN_HARDWARE_SETTINGS, [this](const auto &event) {
            openHardwareSettings({}, event.payload);
        });
        subscriptions.subscribe(OPEN_POWER_SETTINGS, [this](const auto &event) {
            openIdleSettings(powerSettings, {"power_settings", ""}, {}, event.payload);
        });
        subscriptions.subscribe(OPEN_LOCK_SCREEN_SETTINGS, [this](const auto &event) {
            openIdleSettings(lockScreenSettings, {"lock_screen_settings", ""}, {}, event.payload);
        });
        subscriptions.subscribe(OPEN_VOLUMES_SETTINGS, [this](const auto &event) {
            openVolumesSettings({}, event.payload);
        });
        subscriptions.subscribe(VOLUME_VISIBILITY_CHANGED, [this](const auto &event) {
            const auto &[id, visible] = event.payload;
            const auto disk = std::ranges::find(disks, id, &StorageDevice::id);
            if (disk == disks.end()) {
                return;
            }
            const auto preference = volumeVisibility.find(id);
            const auto previous = preference == volumeVisibility.end() ? disk->visibleByDefault : preference->second;
            if (visible == previous) {
                return;
            }
            try {
                EtabliPreferences{}.setVolumeVisibility(id, visible);
            } catch (const std::exception &error) {
                if (volumesSettings) {
                    volumesSettings->setVolumeVisible(id, previous);
                }
                showErrorDialog(_T("etabli_volumes_settings"), error.what());
                return;
            }
            volumeVisibility.insert_or_assign(id, visible);
            if (volumesSettings) {
                volumesSettings->setVolumeVisible(id, visible);
            }
            createDesktopIcons();
        });
#ifdef _WIN32
        subscriptions.subscribe(WindowEvent::STORAGE_CHANGED, window.id, [this](const auto &) {
            refreshStorageDevices();
        });
#endif
        subscriptions.subscribe(OPEN_DESKTOP_BAR_SETTINGS, [this](const auto &event) {
            openDesktopBarSettings({}, event.payload);
        });
        subscriptions.subscribe(DESKTOP_BAR_CONFIGURATION_CHANGED, [this](const auto &event) {
            const WindowStateKey key{"desktop_bar_settings", ""};
            const auto saved = windowStates.load(key);
            auto state = saved.value_or(WindowState{});
            state.rect = desktopBarSettings ? desktopBarSettings->getRect() : getInitialWindowRect(saved);
            state.desktopBar = event.payload;
            windowStates.save(key, state);
            if (desktopBarPosition != event.payload.position) {
                desktopBarPosition = event.payload.position;
                const auto bottom = desktopBarPosition == DesktopBarPosition::BOTTOM;
                if (barWindow) {
                    barWindow->setBarAtBottom(bottom);
                } else {
                    desktopBar->setAlignment(bottom ? ui::Alignment::BOTTOM : ui::Alignment::TOP);
                    createDesktopIcons();
                }
#ifdef _WIN32
                updateDesktopWorkArea();
#endif
            }
        });
        subscriptions.subscribe(OPEN_SESSION_ACTIONS_SETTINGS, [this](const auto &) { openSessionActionsSettings(); });
        subscriptions.subscribe(OPEN_DATE_TIME_SETTINGS, [this](const auto &) { openDateTimeSettings(); });
        subscriptions.subscribe(KeyEvent::GLOBAL_SHORTCUT, [this](const auto &signal) {
            const auto &input = signal.payload;
            auto *source = input.windowId == window.id ? &window : sessionWindows.find(input.windowId);
            if (!source || input.handled) {
                return;
            }
            if (capturedKeys.contains(input.key.code) || (keymapSettings && keymapSettings->capture(input.key))) {
                capturedKeys.insert(input.key.code);
                input.handled = true;
                return;
            }

            if (Keymap::instance().match(ShortcutContext::DESKTOP, input.key) == ShortcutCommand::SCREENSHOT) {
                if (capturedKeys.insert(input.key.code).second) {
                    ctx().events.push(OPEN_SCREENSHOT);
                }
                input.handled = true;
                return;
            }

            const auto focused = source->getUiFocusedWindow();
            if (source == &window && input.key.code == KeyCode::f4 && input.key.modifiers.alt &&
                !input.key.modifiers.ctrl && !input.key.modifiers.super && !input.key.modifiers.shift &&
                (!focused || focused == desktop) && window.getUiCycleWindows(*desktop).empty()) {
                openLogoutDialog(std::nullopt);
                input.handled = true;
                return;
            }
            if (!focused) {
                return;
            }
            if (input.key.code == KeyCode::escape && !input.key.modifiers.ctrl && !input.key.modifiers.alt &&
                !input.key.modifiers.super && !input.key.modifiers.shift) {
                if (const auto workbench = std::dynamic_pointer_cast<WorkbenchWindow>(focused);
                    workbench && workbench->clearNameFilter()) {
                    capturedKeys.insert(input.key.code);
                    input.handled = true;
                    return;
                }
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
            if (event.windowId == window.id || sessionWindows.find(event.windowId)) {
                capturedKeys.erase(event.payload.code);
            }
        });
        subscriptions.subscribe(OPEN_LOGOUT, [this](const auto &event) { openLogoutDialog(event.payload); });
        subscriptions.subscribe(CANCEL_LOGOUT, [this](const auto &) {
            if (!sessionActionResult.valid()) {
                closeLogoutDialog();
            }
        });
        subscriptions.subscribe(REQUEST_SESSION_ACTION, [this](const auto &event) {
            requestSessionAction(event.payload);
        });
        if (sessionMode != SessionMode::APPLICATION) {
            displayWatcher = std::make_unique<WaylandDisplaySettings>();
            subscriptions.subscribe(MainLoop::PROCESS, [this](const auto &) { pollDisplaySettings(); });
        }
        subscriptions.subscribe(MainLoop::PROCESS, [this](const auto &) {
#ifdef _WIN32
            updateDesktopWorkArea();
#endif
#ifdef ETABLI_SESSION_LOCK
            if (sessionMode == SessionMode::LOGIN) {
                const auto now = std::chrono::steady_clock::now();
                if (!lockScreen && now >= nextLockConnection) {
                    nextLockConnection = now + std::chrono::seconds{1};
                    auto locker = std::make_unique<Lock>(this->appearance);
                    if (locker->connect()) {
                        lockScreen = std::move(locker);
                    }
                }
                if (lockScreen && !lockScreen->process()) {
                    lockScreen.reset();
                    nextLockConnection = now + std::chrono::seconds{1};
                }
            }
#endif
#ifdef __linux__
            if (fileChooserPortal) {
                fileChooserPortal->process();
            }
            const auto storageNow = std::chrono::steady_clock::now();
            if (processStorageDeviceEvents() || storageNow >= nextVolumePoll) {
                nextVolumePoll = storageNow + std::chrono::seconds{2};
                refreshStorageDevices();
            }
#endif
            pollDesktopShortcuts();
            updateLogoutDialog();
            updateGlobalShortcuts();
            updateScreenshotCapture();
        });
        subscriptions.subscribe(MainLoop::BEFORE_WINDOW_CLOSE, [this](const auto &event) {
            if (event.payload == &window && !skipAutomaticSessionSave) {
                saveWindowSession();
            }
        });
        subscriptions.subscribe(MainLoop::QUIT, [this](const auto &) {
            if (window.isOpen() && !skipAutomaticSessionSave) {
                if (!saveWindowSession() && sessionMode == SessionMode::LOGIN) {
                    Log::warning("Could not save Établi session before exit");
                }
            }
        });
        restoreWindowSession();
    }

    int EtabliWindow::run(
        MainLoop &mainLoop,
        const std::function<bool()> &isInterrupted) {
#ifdef ETABLI_POLKIT_AGENT
        if (barWindow && sessionMode == SessionMode::LOGIN) {
            authenticationAgent = std::make_unique<AuthenticationAgent>();
        }
#endif
        if (barWindow) {
            barWindow->setCloseRequestHandler([&mainLoop] { mainLoop.requestQuit(); });
        }
        return mainLoop.run(
            [&] {
#ifdef ETABLI_POLKIT_AGENT
                pollAuthentication();
#endif
                std::vector windows{&window};
                if (barWindow) {
                    windows.push_back(barWindow.get());
                    if (auto *popup = barWindow->getLayerPopup()) {
                        windows.push_back(popup);
                    }
                }
                sessionWindows.appendWindows(windows);
                std::erase_if(launcherChooserWindows, [](const auto &chooser) { return !chooser->isOpen(); });
                for (const auto &chooser : launcherChooserWindows) {
                    windows.push_back(chooser.get());
                }
#ifdef __linux__
                if (fileChooserPortal) {
                    fileChooserPortal->appendWindows(windows);
                }
#endif
                return windows;
            },
            [&] {
                return !window.isOpen() || (barWindow && !barWindow->isOpen()) || (isInterrupted && isInterrupted());
            });
    }

#ifdef ETABLI_POLKIT_AGENT
    void EtabliWindow::pollAuthentication() {
        if (!authenticationAgent) {
            return;
        }
        authenticationAgent->poll();
        const auto *request = authenticationAgent->getRequest();
        if (authenticationDialog && (!request || authenticationDialog->getRequestId() != request->id)) {
            const auto closing = std::exchange(authenticationDialog, {});
            closing->close();
        }
        if (!request) {
            return;
        }
        if (authenticationDialog) {
            authenticationDialog->update(*request);
            return;
        }
        try {
            auto dialog = std::make_shared<AuthenticationDialog>(
                *authenticationAgent,
                *request,
                appearance,
                getWorkspace());
            const auto &rect = dialog->getRect();
            const auto scale = window.getClientSize().height / VECTOR_2D_SCREEN_SIZE;
            sessionWindows.attach(
                dialog,
                WindowStateKey{"authentication", ""},
                WindowSize{
                    static_cast<int>(std::clamp(rect.width * scale, 1.0f, 65535.0f)),
                    static_cast<int>(std::clamp(rect.height * scale, 1.0f, 65535.0f)),
                });
            sessionWindows.activate(dialog);
            authenticationDialog = std::move(dialog);
        } catch (const std::exception &error) {
            Log::warning("Could not display the Établi authentication dialog: ", error.what());
            authenticationAgent->cancel(request->id);
        }
    }
#endif

    void EtabliWindow::openLogoutDialog(const std::optional<Rect> &anchor) {
        if (logoutDialog || sessionActionResult.valid()) {
            return;
        }

        logoutPreviousFocus = window.getUiFocusedWindow();
        logoutPopupAnchor = barWindow ? anchor : std::nullopt;
        logoutDialog = std::make_shared<LogoutDialog>(appearance, logoutPopupAnchor ? std::nullopt : anchor);
        logoutDialog->add(*desktop);
        sessionActions = runSessionTask([mode = sessionMode] { return getAvailableSessionActions(mode); });
    }

    void EtabliWindow::showLogoutPopup(
        const std::vector<SessionAction> &actions,
        theme::Size size) {
        const auto anchor = *std::exchange(logoutPopupAnchor, std::nullopt);
        const auto clientSize = window.getClientSize();
        const auto &renderer = desktop->getRenderer();
        const Point2D canvasUnitsPerPixel{
            renderer.getCanvasWidth() / clientSize.width,
            renderer.getCanvasHeight() / clientSize.height};
        const auto dialog = std::make_shared<LogoutDialog>(appearance, std::nullopt);
        dialog->setActions(actions);
        try {
            auto *popup = barWindow->showLayerPopup(
                dialog,
                anchor,
                {static_cast<int>(std::clamp(std::ceil(size.width / canvasUnitsPerPixel.x), 1.0f, 65535.0f)),
                 static_cast<int>(std::clamp(std::ceil(size.height / canvasUnitsPerPixel.y), 1.0f, 65535.0f))},
                canvasUnitsPerPixel);
            if (!popup) {
                closeLogoutDialog();
                return;
            }
            popup->setCloseRequestHandler([this] { closeLogoutDialog(); });
        } catch (const std::exception &error) {
            closeLogoutDialog();
            showErrorDialog(_T("etabli_logout"), error.what());
            return;
        }

        const auto measuringDialog = std::exchange(logoutDialog, dialog);
        measuringDialog->close();
        dialog->showActions();
    }

    void EtabliWindow::closeLogoutDialog() {
        logoutPopupAnchor.reset();
        if (logoutDialog) {
            const auto dialog = std::exchange(logoutDialog, {});
            dialog->close();
            logoutPreviousFocus.reset();
        }
    }

    void EtabliWindow::requestSessionAction(SessionAction action) {
        if (sessionMode != SessionMode::APPLICATION && window.handles().system != WindowSystem::win32 &&
            action == SessionAction::LOGOUT) {
            ctx().events.push(QUIT);
            return;
        }

        if (sessionMode == SessionMode::NESTED || sessionActionResult.valid()) {
            return;
        }

        if (endsSession(action)) {
            skipAutomaticSessionSave = (sessionMode != SessionMode::LOGIN && !saveExternalSession) ||
                                       saveWindowSession();
            if (!skipAutomaticSessionSave) {
                Log::warning("Could not save Établi session before the power action");
            }
        }
        const auto direct = !logoutDialog;
        if (logoutDialog) {
            logoutDialog->setBusy();
        }
        sessionActionResult = runSessionTask([action, direct, mode = sessionMode]() -> std::optional<std::string> {
            if (direct) {
                const auto available = getAvailableSessionActions(mode);
                if (std::ranges::find(available, action) == available.end()) {
                    if (action == SessionAction::LOCK) {
                        Log::warning("Session locking is unavailable in this Établi session");
                    }
                    return std::string{};
                }
            }
            return performSessionAction(action, mode);
        });
    }

    void EtabliWindow::updateLogoutDialog() {
        using namespace std::chrono_literals;
        if (sessionActions.valid() && sessionActions.wait_for(0s) == std::future_status::ready) {
            auto actions = sessionActions.get();
            if (sessionMode == SessionMode::LOGIN) {
                SessionActionSelection available;
                for (const auto action : actions) {
                    available.set(static_cast<std::size_t>(action));
                }
                desktopBar->setAvailableSessionActions(available);
            }
            if (logoutDialog) {
                logoutDialog->setActions(actions);
                const auto layout = logoutDialog->measureActions();
                if (logoutPopupAnchor) {
                    showLogoutPopup(actions, layout);
                } else {
                    logoutDialog->placeActions(layout);
                }
            }
        }
        if (sessionActionResult.valid() && sessionActionResult.wait_for(0s) == std::future_status::ready) {
            const auto error = sessionActionResult.get();
            closeLogoutDialog();
            if (error) {
                skipAutomaticSessionSave = false;
                showErrorDialog(
                    _T("etabli_logout_failed"),
                    error->empty() ? _T("etabli_session_action_unavailable") : *error);
            }
        }
    }

    void EtabliWindow::showErrorDialog(
        const std::string &title,
        const std::string &message,
        const ui::Window *parent) {
        Log::warning(title, " ", message);
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            title,
            message,
            std::vector<std::string>{_T("etabli_logout_close")});
        dialog->setOnClose([weak = std::weak_ptr{dialog}](auto) {
            if (const auto confirmation = weak.lock()) {
                confirmation->close();
            }
        });
        dialog->add(parent ? *parent : *desktop);
        dialog->show();
    }

    void EtabliWindow::startDesktopShortcutWatcher() {
        std::error_code error;
        if (!shortcutWatcher && !shortcutDirectory.empty() && std::filesystem::is_directory(shortcutDirectory, error)) {
            try {
                auto watcher = std::make_unique<DirectoryWatcher>(
                    shortcutDirectory,
                    DirectoryWatcher::Options{.recursive = false});
                watcher->start();
                shortcutWatcher = std::move(watcher);
            } catch (const std::exception &failure) {
                Log::warning("Desktop shortcuts: ", failure.what());
            }
        }
    }

    void EtabliWindow::pollDesktopShortcuts() {
        if (!shortcutWatcher) {
            return;
        }
        const auto batch = shortcutWatcher->takeChanges();
        if (batch && (batch->rescan || std::ranges::any_of(batch->changes, [](const auto &change) {
                          return !change.directory && isLauncherFile(std::filesystem::u8path(change.path));
                      }))) {
            createDesktopIcons();
        }
    }

    void EtabliWindow::createDesktopShortcuts(const DesktopShortcutRequest &request) {
        auto position = request.position;
        const auto save = [&](const DesktopShortcut &shortcut) {
            const auto file = saveDesktopShortcut(shortcutDirectory, shortcut);
            if (position) {
                const auto &layout = appearance.getLayout();
                auto &point = *position;
                if (point.x + layout.desktopIconSize.width > getWorkspace().width) {
                    point.x = layout.desktopPadding;
                    point.y += layout.desktopIconSize.height + layout.desktopPadding;
                }
                if (!windowStates.saveDesktopIconPosition("shortcut/" + fileDisplayName(file.filename()), point)) {
                    throw std::runtime_error{_T("etabli_desktop_shortcut_position_failed")};
                }
                point.x += layout.desktopIconSize.width + layout.desktopPadding;
            }
        };
        try {
            for (const auto &shortcut : request.shortcuts) {
                save(shortcut);
            }
            for (const auto &path : request.paths) {
                save(makePathShortcut(path));
            }
        } catch (const std::exception &error) {
            showErrorDialog(_T("etabli_desktop_shortcut_save_failed"), error.what());
        }
        startDesktopShortcutWatcher();
        createDesktopIcons();
    }

    std::shared_ptr<LauncherEditor> EtabliWindow::openLauncherEditor(
        const LauncherRequest &initialRequest,
        std::optional<WindowState> restoredState) {
        auto request = initialRequest;
        const auto identity = std::pair{request.application, request.source};
        if (const auto found = launcherEditors.find(identity); found != launcherEditors.end()) {
            sessionWindows.activate(found->second.second);
            return found->second.second;
        }
        const WindowStateKey key{
            request.application ? "application_launcher_editor" : "desktop_launcher_editor",
            fileDisplayName(request.source)};
        std::shared_ptr<LauncherEditor> editor;
        try {
            auto fields = request.source.empty()
                              ? LauncherFields{request.application ? LauncherKind::APPLICATION : LauncherKind::LINK}
                              : readLauncher(request.source);
            if (restoredState && !restoredState->selection.empty()) {
                std::istringstream input{restoredState->selection};
                bool positioned{};
                Point2D position{};
                input >> std::quoted(request.id) >> positioned >> position.x >> position.y;
                if (positioned) {
                    request.position = position;
                }
                auto draft = fields;
                if (input >> std::quoted(draft.name) >> std::quoted(draft.comment) >> std::quoted(draft.target) >>
                    std::quoted(draft.arguments) >> std::quoted(draft.directory) >> std::quoted(draft.icon) >>
                    draft.startupNotification >> draft.terminal >> draft.iconIndex) {
                    fields = std::move(draft);
                }
            }
            const auto state = restoredState ? restoredState : windowStates.load(key);
            editor = std::make_shared<LauncherEditor>(
                getWorkspace(),
                state ? state->rect : appearance.getLauncherEditorInitialRect(),
                appearance,
                std::move(fields),
                [this, request](const auto &values) { return saveLauncher(request, values); },
                [this](auto chooser) { launcherChooserWindows.push_back(std::move(chooser)); });
            sessionWindows.attach(editor, key);
        } catch (const std::exception &error) {
            if (editor) {
                editor->close();
            }
            showErrorDialog(_T("etabli_launcher_read_failed"), error.what());
            return {};
        }
        launcherEditors.emplace(identity, std::pair{request, editor});
        const auto save = [this, weak = std::weak_ptr{editor}, key](const auto &) {
            if (const auto current = weak.lock()) {
                windowStates.save(key, {.rect = current->getRect()});
            }
        };
        editor->subscribe(ui::FloatingWindow::OnGeometryCommitted, editor->id, save);
        editor->subscribe(ui::UIEvent::OnClose, editor->id, [this, identity, save](const auto &event) {
            save(event);
            if (const auto found = launcherEditors.find(identity); found != launcherEditors.end()) {
                const auto closing = found->second.second;
                launcherEditors.erase(found);
                closing->close();
            }
        });
        sessionWindows.activate(editor);
        return editor;
    }

    bool EtabliWindow::saveLauncher(
        const LauncherRequest &request,
        LauncherFields fields) {
        const auto editor = launcherEditors.find({request.application, request.source});
        const auto *parent = editor == launcherEditors.end() ? nullptr : editor->second.second.get();
        const auto empty = [](std::string_view text) {
            return text.find_first_not_of(" \t\r\n") == std::string_view::npos;
        };
        if (empty(fields.name) || (empty(fields.target) && fields.kind != LauncherKind::WINDOWS_LINK)) {
            showErrorDialog(_T("etabli_launcher_save_failed"), _T("etabli_launcher_required"), parent);
            return false;
        }
        try {
            if (fields.kind == LauncherKind::LINK && std::filesystem::u8path(fields.target).is_absolute()) {
                fields.target = makePathShortcut(std::filesystem::u8path(fields.target)).url;
            }
            if (fields.kind == LauncherKind::LINK && !fields.target.starts_with("file://") &&
                !fields.target.starts_with("etabli:") && !fields.target.starts_with("mailto:") &&
                !isWebUrl(fields.target)) {
                showErrorDialog(_T("etabli_launcher_save_failed"), _T("etabli_launcher_invalid_target"), parent);
                return false;
            }
            std::filesystem::path file;
#ifdef _WIN32
            if (fields.kind == LauncherKind::WINDOWS_LINK || fields.kind == LauncherKind::INTERNET_SHORTCUT) {
                file = writeWindowsShortcut(request.source, fields);
            } else
#endif
            {
                auto destination = request.source;
                auto directory = shortcutDirectory;
                if (request.application) {
                    directory = ToolCatalog::getUserLauncherDirectory();
                    if (!destination.empty() && destination.parent_path() != directory) {
                        auto name = std::filesystem::u8path(request.id).filename();
                        if (name.extension() != ".desktop") {
                            name = destination.filename();
                        }
                        destination = directory / name;
                    }
                }
                const auto source = !destination.empty() && destination != request.source &&
                                            std::filesystem::exists(destination)
                                        ? destination
                                        : request.source;
                file = writeDesktopLauncher(source, destination, directory, fields);
            }
            if (request.application) {
                ctx().events.push(APPLICATION_LAUNCHERS_CHANGED);
            } else {
                auto position = request.position;
                if (!request.source.empty() && request.source != file) {
                    position = windowStates.loadDesktopIconPosition(
                        "shortcut/" + fileDisplayName(request.source.filename()));
                }
                if (position &&
                    !windowStates.saveDesktopIconPosition("shortcut/" + fileDisplayName(file.filename()), *position)) {
                    showErrorDialog(
                        _T("etabli_launcher_save_failed"),
                        _T("etabli_desktop_shortcut_position_failed"),
                        parent);
                }
                startDesktopShortcutWatcher();
                createDesktopIcons();
            }
            return true;
        } catch (const std::exception &error) {
            showErrorDialog(_T("etabli_launcher_save_failed"), error.what(), parent);
            return false;
        }
    }

    void EtabliWindow::openLauncherFile(
        const std::filesystem::path &file,
        const LauncherFields &fields) {
        if (fields.kind == LauncherKind::LINK) {
            openDesktopShortcut({fields.name, fields.target, fields.icon});
            return;
        }
        try {
            ctx().events.push(SHOW_WAIT_CURSOR);
            if (fields.kind == LauncherKind::APPLICATION) {
                ToolCatalog{}.launch(
                    {.kind = DesktopEntryKind::TOOL,
                     .id = {},
                     .label = fields.name,
                     .icon = fields.icon,
                     .target = file,
                     .category = {}});
            } else {
                openFile(file);
            }
        } catch (const std::exception &error) {
            showErrorDialog(_T("etabli_desktop_shortcut_open_failed"), error.what());
        }
    }

    void EtabliWindow::openDesktopShortcut(const DesktopShortcut &shortcut) {
        constexpr std::string_view app = "etabli:app/";
        constexpr std::string_view category = "etabli:category/";
        constexpr std::string_view settings = "etabli:settings/";
        const std::string_view url = shortcut.url;
        try {
            if (url.starts_with("file://")) {
                const auto path = shortcutFilePath(url);
                if (path.is_absolute() && std::filesystem::is_directory(path)) {
                    ctx().events.push(
                        OPEN_DIRECTORY,
                        DirectoryRequest{
                            "directory/" + WindowStateStore::directoryKey(path).key,
                            shortcut.label,
                            {path}});
                    return;
                }
                if (path.is_absolute() && std::filesystem::exists(path)) {
                    ctx().events.push(SHOW_WAIT_CURSOR);
                    openFile(path);
                    return;
                }
            } else if (isWebUrl(url) || url.starts_with("mailto:")) {
                ctx().events.push(SHOW_WAIT_CURSOR);
                openWebUrl(url);
                return;
            } else if (url.starts_with(app)) {
                ctx().events.push(SHOW_WAIT_CURSOR);
                ctx().events.push(LAUNCH_TOOL, decodeShortcutUrl(url.substr(app.size())));
                return;
            } else if (url.starts_with(category)) {
                ctx().events.push(OPEN_CATEGORY, {decodeShortcutUrl(url.substr(category.size()))});
                return;
            } else if (
                url.starts_with(settings) && openSettingsShortcut(decodeShortcutUrl(url.substr(settings.size())))) {
                return;
            }
            showErrorDialog(_T("etabli_desktop_shortcut_open_failed"), shortcut.label);
        } catch (const std::exception &error) {
            showErrorDialog(_T("etabli_desktop_shortcut_open_failed"), shortcut.label + "\n" + error.what());
        }
    }

    void EtabliWindow::createDesktopIcons() {
        const auto &layout = appearance.getLayout();
        desktop->getWidget().setFocusChildrenOnBackgroundClick(false);
        for (const auto &tooltip : desktopIconTooltips) {
            tooltips.unwatch(tooltip);
        }
        desktopIconTooltips.clear();
        if (desktopIcons) {
            desktop->remove(std::exchange(desktopIcons, {}));
        }
        desktopIcons = desktop->create<ui::Panel>(ui::Alignment::FILL);
        const auto &surface = desktopIcons;
        surface->setFocusChildrenOnBackgroundClick(false);
        surface->setDrawBackground(false);
        Point2D nextPosition{layout.desktopPadding, layout.desktopPadding};
        const auto openOnDoubleClick = EtabliPreferences{}.getOpenOnDoubleClick();
        const auto addIcon = [&](const std::string &key,
                                 const std::string &title,
                                 const std::filesystem::path &glyph,
                                 auto action,
                                 std::shared_ptr<const Image> image = {}) {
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
            const auto placeIcon = [this, position, weak = std::weak_ptr{icon}] {
                if (const auto widget = weak.lock()) {
                    const auto &area = widget->getParent()->getRect();
                    const auto &rect = widget->getRect();
                    const auto x = std::clamp(position->x, 0.0f, std::max(0.0f, area.width - rect.width));
                    const auto bottom = desktopBarPosition == DesktopBarPosition::BOTTOM ? getWorkspace().y : area.y;
                    const auto height = area.y + area.height - bottom;
                    const auto y = std::clamp(position->y, 0.0f, std::max(0.0f, height - rect.height));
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
            const bool shortcut = key.starts_with("shortcut/");
            icon->setOpenOnDoubleClick(!shortcut && openOnDoubleClick);
            if (!shortcut) {
                icon->subscribe(OPEN_ON_DOUBLE_CLICK_CHANGED, [weak = std::weak_ptr{icon}](const auto &event) {
                    if (const auto widget = weak.lock()) {
                        widget->setOpenOnDoubleClick(event.payload);
                    }
                });
            }
            icon->setPadding(layout.iconPadding);
            icon->setContent(
                title,
                fileDisplayName(appearance.iconPath(glyph)),
                appearance.getGlyphResource(),
                {},
                0.0f,
                std::move(image));
            icon->subscribe(ui::DesktopIcon::ACTIVATED, icon->id, [action](const auto &) { action(); });
            return icon;
        };

        using IconMenuAction = std::pair<std::string, std::function<void()>>;
        const auto connectIconMenu =
            [this](const std::shared_ptr<ui::DesktopIcon> &icon, std::vector<IconMenuAction> actions) {
                icon->setSecondaryActivationEnabled(true);
                auto entries = std::make_shared<const std::vector<IconMenuAction>>(std::move(actions));
                icon->subscribe(
                    ui::DesktopIcon::SECONDARY_ACTIVATED,
                    icon->id,
                    [this, weak = std::weak_ptr{icon}, entries](const auto &event) {
                        if (!weak.expired()) {
                            const auto &position = event.payload;
                            window.addUiWindow(
                                std::make_shared<ui::PopupMenu>(
                                    Rect{position.x, position.y, 0, 0},
                                    [entries](ui::MenuBox &menu) {
                                        for (const auto &entry : *entries) {
                                            menu.addItem(entry.first);
                                        }
                                    },
                                    [entries](int index) {
                                        if (index >= 0 && static_cast<std::size_t>(index) < entries->size()) {
                                            (*entries)[index].second();
                                        }
                                    }));
                        }
                    });
            };

        for (const auto &disk : disks) {
            const auto preference = volumeVisibility.find(disk.id);
            if (!(preference == volumeVisibility.end() ? disk.visibleByDefault : preference->second)) {
                continue;
            }
            const auto key = "disk/" + disk.id;
            const auto icon = addIcon(key, disk.name, "etabli-disk.svg", [this, id = disk.id, key] {
                const auto current = std::ranges::find(disks, id, &StorageDevice::id);
                if (current == disks.end()) {
                    return;
                }
                if (!current->volumes.empty()) {
                    ctx().events.push(OPEN_DIRECTORY, DirectoryRequest{key, current->name, current->volumes});
                    return;
                }
#ifdef __linux__
                if (!volumesMounting.insert(id).second) {
                    return;
                }
                openStorageDevice(
                    *current,
                    [this, lifetime = std::weak_ptr{volumeMountLifetime}, id, key, title = current->name](
                        auto path,
                        auto error) {
                        if (lifetime.expired()) {
                            return;
                        }
                        volumesMounting.erase(id);
                        if (!path.empty()) {
                            refreshStorageDevices();
                            ctx().events.push(OPEN_DIRECTORY, DirectoryRequest{key, title, {std::move(path)}});
                        } else {
                            showErrorDialog(
                                _T("etabli_open_volume_failed"),
                                error.empty() ? _T("etabli_volume_unavailable") : error);
                        }
                    });
#else
                showErrorDialog(_T("etabli_open_volume_failed"), _T("etabli_volume_unavailable"));
#endif
            });
            connectIconMenu(icon, {{_T("etabli_hide_volume"), [id = disk.id] {
                                        ctx().events.push(VOLUME_VISIBILITY_CHANGED, {id, false});
                                    }}});
        }
        const auto homeTitle = _T("etabli_home");
        const auto home = addIcon(
            "home",
            homeTitle,
            "etabli-folder-home.svg",
            [request = DirectoryRequest{"home", homeTitle, {homeDirectory}}] {
                ctx().events.push(OPEN_DIRECTORY, request);
            });
        home->setEnabled(!homeDirectory.empty());
        addIcon("applications", _T("etabli_applications"), "etabli-applications.svg", [] {
            ctx().events.push(OPEN_CATEGORY, {});
        });
        addIcon("settings", _T("etabli_settings"), appearance.getSettingsIcon(), [] {
            ctx().events.push(OPEN_SETTINGS);
        });
        addIcon("trash", _T("etabli_trash_window"), "etabli-trash.svg", [] { ctx().events.push(OPEN_TRASH); });
        if (shortcutDirectory.empty()) {
            return;
        }
        std::error_code error;
        std::vector<std::filesystem::path> files;
        for (std::filesystem::directory_iterator entry{shortcutDirectory, error}, end; !error && entry != end;
             entry.increment(error)) {
            std::error_code status;
            if (isLauncherFile(entry->path()) && entry->is_regular_file(status)) {
                files.push_back(entry->path());
            }
        }
        std::ranges::sort(files);
        for (const auto &file : files) {
            std::optional<LauncherFields> launcher;
            try {
                launcher = readLauncher(file);
            } catch (const std::exception &error) {
                Log::warning("Desktop launcher: ", error.what());
                continue;
            }
            if (launcher->name.empty()) {
                launcher->name = fileDisplayName(file.stem());
            }
            const auto internetShortcut = launcher->kind == LauncherKind::INTERNET_SHORTCUT;
            const auto urlShortcut = internetShortcut ||
                                     (launcher->kind == LauncherKind::LINK &&
                                      (isWebUrl(launcher->target) || launcher->target.starts_with("mailto:")));
            const auto defaultGlyph = urlShortcut ? DEFAULT_WEB_SHORTCUT_ICON : getFileIcon(file);
            const auto useDefaultIcon = launcher->icon.empty() ||
                                        (urlShortcut && launcher->icon == "etabli-applications.svg");
            auto glyph = useDefaultIcon ? std::filesystem::path{defaultGlyph} : std::filesystem::u8path(launcher->icon);
            const auto extension = glyph.extension();
            std::error_code iconError;
            const auto hasCustomGlyph = !useDefaultIcon && (extension == ".svg" || extension == ".png") &&
                                        std::filesystem::is_regular_file(appearance.iconPath(glyph), iconError);
            if (!hasCustomGlyph) {
                glyph = defaultGlyph;
            }
            std::shared_ptr<const Image> image;
#ifdef _WIN32
            if (launcher->kind == LauncherKind::WINDOWS_LINK ||
                (internetShortcut && !useDefaultIcon && !hasCustomGlyph)) {
                const auto bytes = getShellIcon(file.native());
                if (!bytes.empty()) {
                    const auto stamp = std::filesystem::last_write_time(file, iconError);
                    if (!iconError) {
                        image = ctx().images.create(
                            bytes,
                            fileDisplayName(file) + "/" + std::to_string(stamp.time_since_epoch().count()),
                            vireo::ImageFormat::R8G8B8A8_SRGB);
                    }
                }
            }
#endif
            const auto icon = addIcon(
                "shortcut/" + fileDisplayName(file.filename()),
                launcher->name,
                glyph,
                [this, file, fields = *launcher] { openLauncherFile(file, fields); },
                std::move(image));
            if (!launcher->comment.empty()) {
                desktopIconTooltips.push_back(tooltips.watch(icon, launcher->comment, true, true));
            }
            std::vector<IconMenuAction> actions;
            actions.emplace_back(_T("etabli_launcher_edit_shortcut"), [file] {
                ctx().events.push(OPEN_LAUNCHER_EDITOR, {false, file});
            });
            if (launcher->managed) {
                actions.emplace_back(_T("etabli_remove_from_desktop"), [this, file] {
                    std::error_code removeError;
                    std::filesystem::remove(file, removeError);
                    if (removeError) {
                        showErrorDialog(
                            _T("etabli_desktop_shortcut_remove_failed"),
                            fileDisplayName(file.filename()) + "\n" + removeError.message());
                        return;
                    }
                    createDesktopIcons();
                });
            }
            connectIconMenu(icon, std::move(actions));
        }
    }

    void EtabliWindow::refreshStorageDevices() {
        auto updated = getStorageDevices();
        if (updated == disks) {
            return;
        }
        disks = std::move(updated);
        createDesktopIcons();
        if (volumesSettings) {
            volumesSettings->setVolumes(disks, volumeVisibility);
        }
        for (const auto &[id, volumeId] : directoryVolumes) {
            const auto disk = std::ranges::find(disks, volumeId, &StorageDevice::id);
            directories.at(id)->setAvailableVolumeRoots(
                disk == disks.end() ? std::vector<std::filesystem::path>{} : disk->volumes);
        }
    }

    WindowState EtabliWindow::getVolumesSettingsState() const {
        return {.rect = volumesSettings->getRect(), .scrollPosition = volumesSettings->getScrollPosition()};
    }

    void EtabliWindow::openVolumesSettings(
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        if (!volumesSettings) {
            const WindowStateKey key{"volumes_settings", ""};
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            volumesSettings = std::make_shared<VolumesSettingsWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                appearance);
            sessionWindows.attach(volumesSettings, key, {}, {}, source);
            volumesSettings->setVolumes(disks, volumeVisibility);
            if (saved) {
                volumesSettings->setScrollPosition(saved->scrollPosition);
            }
            const auto save = [this, key](const auto &) { windowStates.save(key, getVolumesSettingsState()); };
            volumesSettings->subscribe(ui::FloatingWindow::OnGeometryCommitted, volumesSettings->id, save);
            volumesSettings->subscribe(ui::UIEvent::OnClose, volumesSettings->id, [this, save](const auto &event) {
                save(event);
                const auto closing = std::exchange(volumesSettings, {});
                closing->close();
            });
        }
        sessionWindows.activate(volumesSettings);
    }

    EtabliWindow::~EtabliWindow() {
#ifdef ETABLI_POLKIT_AGENT
        if (authenticationDialog) {
            const auto closing = std::exchange(authenticationDialog, {});
            closing->close();
        }
#endif
        if (screenshotWorker.joinable()) {
            screenshotWorker.request_stop();
            screenshotWorker.join();
        }
        removeScreenshot(screenshotPath);
    }

    void EtabliWindow::openCalendar(std::optional<WindowState> restoredState) {
        NativeWindow *source{};
        if (const auto focused = sessionWindows.getFocused(); focused && focused->isAttached()) {
            source = &focused->getNativeWindow();
        }
        if (!calendar) {
            const auto &key = CalendarWindow::STATE_KEY;
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            auto rect = getInitialWindowRect(saved);
            if (!saved) {
                const auto style = appearance.getCalendarStyle();
                const auto &layout = appearance.getLayout();
                rect.width = style.width + 2.0f * layout.categoryFramePadding;
                rect.height = style.height + layout.categoryTitleHeight + 2.0f * layout.categoryFramePadding;
            }
            calendar = std::make_shared<CalendarWindow>(
                getWorkspace(),
                rect,
                appearance,
                saved ? std::string_view{saved->selection} : std::string_view{});
            sessionWindows.attach(calendar, key);
            const auto save = [this](const auto &) {
                if (calendar) {
                    windowStates.save(CalendarWindow::STATE_KEY, calendar->getState());
                }
            };
            calendar->subscribe(ui::FloatingWindow::OnGeometryCommitted, calendar->id, save);
            calendar->subscribe(ui::Calendar::ON_MONTH_CHANGED, calendar->getCalendar()->id, save);
            calendar->subscribe(ui::UIEvent::OnClose, calendar->id, [this](const auto &) { closeCalendar(); });
        }
        sessionWindows.activate(calendar, source);
    }

    void EtabliWindow::closeCalendar() {
        if (calendar) {
            windowStates.save(CalendarWindow::STATE_KEY, calendar->getState());
            sessionWindows.saveGeometry();
            const auto closing = std::exchange(calendar, {});
            closing->close();
        }
    }

    void EtabliWindow::openLog(std::optional<WindowState> restoredState) {
        NativeWindow *source{};
        if (const auto focused = sessionWindows.getFocused(); focused && focused->isAttached()) {
            source = &focused->getNativeWindow();
        }
        if (!logWindow) {
            const auto &key = LogWindow::STATE_KEY;
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            auto rect = getInitialWindowRect(saved);
            if (!saved) {
                const auto size = appearance.getLogWindowInitialSize();
                rect.width = size.width;
                rect.height = size.height;
            }
            const auto position = saved && saved->selection == "positioned" ? std::optional{saved->scrollPosition}
                                                                            : std::nullopt;
            logWindow = std::make_shared<LogWindow>(getWorkspace(), rect, appearance, position);
            sessionWindows.attach(logWindow, key);
            logWindow->subscribe(ui::FloatingWindow::OnGeometryCommitted, logWindow->id, [this](const auto &) {
                if (logWindow) {
                    windowStates.save(LogWindow::STATE_KEY, logWindow->getState());
                }
            });
            logWindow->subscribe(ui::UIEvent::OnClose, logWindow->id, [this](const auto &) { closeLog(); });
        }
        sessionWindows.activate(logWindow, source);
    }

    void EtabliWindow::closeLog() {
        if (logWindow) {
            windowStates.save(LogWindow::STATE_KEY, logWindow->getState());
            sessionWindows.saveGeometry();
            const auto closing = std::exchange(logWindow, {});
            closing->close();
        }
    }

    void EtabliWindow::openTerminal(std::optional<WindowState> restoredState) {
        NativeWindow *source{};
        if (const auto focused = sessionWindows.getFocused(); focused && focused->isAttached()) {
            source = &focused->getNativeWindow();
        }
        if (!terminalWindow) {
            const auto &key = TerminalWindow::STATE_KEY;
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            auto rect = getInitialWindowRect(saved);
            if (!saved) {
                const auto size = appearance.getTerminalWindowInitialSize();
                rect.width = size.width;
                rect.height = size.height;
            }
            terminalWindow = std::make_shared<TerminalWindow>(
                getWorkspace(),
                rect,
                appearance,
                tooltips,
                saved ? saved->zoom : 1.0f);
            sessionWindows.attach(terminalWindow, key);
            const auto saveState = [this](const auto &) {
                if (terminalWindow) {
                    windowStates.save(TerminalWindow::STATE_KEY, terminalWindow->getState());
                }
            };
            terminalWindow->subscribe(ui::FloatingWindow::OnGeometryCommitted, terminalWindow->id, saveState);
            terminalWindow->subscribe(TerminalWindow::OnZoomChanged, terminalWindow->id, saveState);
            terminalWindow->subscribe(ui::UIEvent::OnClose, terminalWindow->id, [this](const auto &) { closeTerminal(); });
        }
        sessionWindows.activate(terminalWindow, source);
    }

    void EtabliWindow::closeTerminal() {
        if (terminalWindow) {
            windowStates.save(TerminalWindow::STATE_KEY, terminalWindow->getState());
            sessionWindows.saveGeometry();
            const auto closing = std::exchange(terminalWindow, {});
            closing->close();
        }
    }

    WindowState EtabliWindow::getScreenshotState() const {
        const auto options = screenshot->getOptions();
        return {
            .rect = screenshot->getRect(),
            .selection = std::format("{}:{}", static_cast<int>(options.mode), options.delay)};
    }

    void EtabliWindow::openScreenshot(
        std::optional<WindowState> restoredState,
        std::filesystem::path image,
        bool failed) {
        if (screenshotSelection) {
            sessionWindows.activate(screenshotSelection);
            return;
        }
        if (pendingScreenshot || screenshotResult.valid()) {
            return;
        }
        NativeWindow *source{};
        if (const auto focused = sessionWindows.getFocused(); focused && focused->isAttached()) {
            source = &focused->getNativeWindow();
        }
        if (!screenshot) {
            const WindowStateKey key{"screenshot", ""};
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            ScreenshotOptions options;
            if (saved) {
                const auto fields = split(saved->selection, ':');
                if (fields.size() == 2) {
                    const auto read = [](std::string_view text, int limit) {
                        int value{};
                        const auto end = text.data() + text.size();
                        const auto parsed = std::from_chars(text.data(), end, value);
                        return parsed.ec == std::errc{} && parsed.ptr == end ? std::clamp(value, 0, limit) : 0;
                    };
                    options.mode = static_cast<ScreenshotMode>(
                        read(fields[0], static_cast<int>(ScreenshotMode::RECTANGLE)));
                    options.delay = read(fields[1], 60);
                }
            }
            screenshot = std::make_shared<ScreenshotWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                appearance,
                options,
                std::move(image),
                failed);
            sessionWindows.attach(screenshot, key);
            screenshot->subscribe(ui::FloatingWindow::OnGeometryCommitted, screenshot->id, [this, key](const auto &) {
                windowStates.save(key, getScreenshotState());
            });
            screenshot->subscribe(ui::UIEvent::OnClose, screenshot->id, [this](const auto &) { closeScreenshot(); });
            screenshot->subscribe(ScreenshotWindow::RESTART, screenshot->id, [this](const auto &) {
                closeScreenshot();
                openScreenshot();
            });
            screenshot->subscribe(ScreenshotWindow::CAPTURE, screenshot->id, [this](const auto &event) {
                pendingScreenshot = event.payload;
                screenshotReadyAt = std::chrono::steady_clock::now() + std::chrono::milliseconds{200};
                closeScreenshot();
            });
        }
        sessionWindows.activate(screenshot, source);
    }

    void EtabliWindow::closeScreenshot() {
        if (screenshot) {
            windowStates.save({"screenshot", ""}, getScreenshotState());
            sessionWindows.saveGeometry();
            const auto closing = std::exchange(screenshot, {});
            closing->close();
        }
    }

    void EtabliWindow::openScreenshotSelection(
        ScreenshotRegion desktop,
        std::optional<std::vector<ScreenshotRegion>> targets) {
        const WindowStateKey key{"screenshot_selection", ""};
        const auto saved = windowStates.load(key);
        const auto workspace = getWorkspace();
        auto rect = getInitialWindowRect(saved);
        if (!saved) {
            rect.width = workspace.width * 0.8f;
            rect.height = workspace.height * 0.8f;
            rect.x = workspace.x + (workspace.width - rect.width) * 0.5f;
            rect.y = workspace.y + (workspace.height - rect.height) * 0.5f;
        }
        screenshotSelection = std::make_shared<ScreenshotSelectionWindow>(
            workspace,
            rect,
            appearance,
            screenshotPath,
            desktop,
            std::move(targets));
        sessionWindows.attach(screenshotSelection, key);
        screenshotSelection->subscribe(
            ui::FloatingWindow::OnGeometryCommitted,
            screenshotSelection->id,
            [this, key](const auto &) { windowStates.save(key, {.rect = screenshotSelection->getRect()}); });
        screenshotSelection->subscribe(
            ScreenshotSelectionWindow::SELECTED,
            screenshotSelection->id,
            [this](const auto &event) {
                pendingScreenshotRegion = event.payload;
                screenshotReadyAt = std::chrono::steady_clock::now() + std::chrono::milliseconds{200};
                closeScreenshotSelection();
            });
        screenshotSelection->subscribe(ui::UIEvent::OnClose, screenshotSelection->id, [this](const auto &) {
            closeScreenshotSelection();
            pendingScreenshot.reset();
            removeScreenshot(std::exchange(screenshotPath, {}));
            openScreenshot();
        });
        sessionWindows.activate(screenshotSelection);
    }

    void EtabliWindow::closeScreenshotSelection() {
        if (screenshotSelection) {
            windowStates.save({"screenshot_selection", ""}, {.rect = screenshotSelection->getRect()});
            sessionWindows.saveGeometry();
            const auto closing = std::exchange(screenshotSelection, {});
            closing->close();
        }
    }

    void EtabliWindow::updateScreenshotCapture() {
        if (screenshotSelection) {
            return;
        }
        if (pendingScreenshot && std::chrono::steady_clock::now() >= screenshotReadyAt) {
            const auto options = *pendingScreenshot;
            const auto system = window.handles().system;
            if (screenshotPath.empty()) {
                screenshotPath = createScreenshotPath();
            }
            if (screenshotPath.empty()) {
                pendingScreenshot.reset();
                pendingScreenshotRegion.reset();
                openScreenshot({}, {}, true);
                return;
            }
#ifdef ETABLI_SCREENSHOT_WAYLAND
            if (system == WindowSystem::wayland && options.mode != ScreenshotMode::SCREEN && !pendingScreenshotRegion) {
                auto failure = ScreenshotResult::FAILED;
                try {
                    const auto windows = options.mode == ScreenshotMode::WINDOW ? window.getScreenshotWindows()
                                                                                : std::nullopt;
                    auto preview = captureWaylandPreview(options.mode, windows, screenshotPath);
                    if (preview) {
                        openScreenshotSelection(preview->desktop, std::move(preview->targets));
                        return;
                    }
                    failure = preview.error();
                } catch (const std::exception &error) {
                    Log::warning(error.what());
                    closeScreenshotSelection();
                }
                pendingScreenshot.reset();
                removeScreenshot(std::exchange(screenshotPath, {}));
                openScreenshot({}, {}, failure == ScreenshotResult::FAILED);
                return;
            }
#endif
            const auto region = std::exchange(pendingScreenshotRegion, {});
            pendingScreenshot.reset();
            std::packaged_task<ScreenshotResult(std::stop_token)> task{
                [options, system, region, path = screenshotPath](std::stop_token stop) {
                    return captureScreenshot(options, system, region, path, stop);
                }};
            screenshotResult = task.get_future();
            screenshotWorker = std::jthread{[task = std::move(task)](std::stop_token stop) mutable { task(stop); }};
        }
        if (!screenshotResult.valid() ||
            screenshotResult.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
            return;
        }
        auto result = ScreenshotResult::FAILED;
        try {
            result = screenshotResult.get();
        } catch (const std::exception &error) {
            Log::warning(error.what());
        }
        auto path = std::exchange(screenshotPath, {});
        if (result != ScreenshotResult::CAPTURED) {
            removeScreenshot(path);
            path.clear();
        }
        openScreenshot({}, std::move(path), result == ScreenshotResult::FAILED);
    }

    void EtabliWindow::updateGlobalShortcuts() {
        GlobalShortcuts::Bindings bindings;
#ifdef _WIN32
        constexpr std::pair<ShortcutCommand, WindowCommand> windowCommands[]{
            {ShortcutCommand::SNAP_WINDOW_LEFT, WindowCommand::SNAP_LEFT},
            {ShortcutCommand::SNAP_WINDOW_RIGHT, WindowCommand::SNAP_RIGHT},
            {ShortcutCommand::MAXIMIZE_WINDOW, WindowCommand::MAXIMIZE},
            {ShortcutCommand::MINIMIZE_WINDOW, WindowCommand::MINIMIZE},
            {ShortcutCommand::FULLSCREEN_WINDOW, WindowCommand::FULLSCREEN},
        };
        static_assert(
            GlobalShortcuts::firstWindowSlot + std::size(windowCommands) == GlobalShortcuts::Bindings{}.size());
        const auto manageWindows = sessionMode == SessionMode::LOGIN && window.handles().system == WindowSystem::win32;
#endif
        std::size_t slot{};
        for (const auto &entry : Keymap::instance().getEntries()) {
#ifdef _WIN32
            if (manageWindows && entry.binding) {
                const auto command = std::ranges::find_if(windowCommands, [&entry](const auto &candidate) {
                    return candidate.first == entry.command;
                });
                if (command != std::end(windowCommands)) {
                    if (const auto chord = std::get_if<KeyChord>(&*entry.binding)) {
                        bindings[GlobalShortcuts::firstWindowSlot + (command - std::begin(windowCommands))] = *chord;
                    }
                }
            }
#endif
            if (entry.command == ShortcutCommand::SHOW_DESKTOP && entry.binding) {
                if (const auto chord = std::get_if<KeyChord>(&*entry.binding)) {
                    bindings[GlobalShortcuts::desktopSlot] = *chord;
                }
            }
            if (entry.command == ShortcutCommand::SCREENSHOT && slot < GlobalShortcuts::desktopSlot) {
                if (entry.binding) {
                    if (const auto chord = std::get_if<KeyChord>(&*entry.binding)) {
                        bindings[slot] = *chord;
                    }
                }
                ++slot;
            }
        }
        if (keymapSettings && keymapSettings->isCapturing()) {
            bindings = {};
        }
        if (window.handles().system == WindowSystem::wayland) {
            for (std::size_t index = 0; index <= GlobalShortcuts::desktopSlot; ++index) {
                unsigned code{};
                char32_t symbol{};
                unsigned mask{};
                if (const auto &chord = bindings[index]) {
                    if (const auto physical = std::get_if<KeyCode>(&chord->key)) {
                        code = static_cast<unsigned>(*physical);
                    } else {
                        symbol = upperAscii(std::get<char32_t>(chord->key));
                    }
                    mask = modifierMask(chord->modifiers);
                }
                window.setScreenshotShortcut(index, code, symbol, mask);
            }
        }
        auto activated = globalShortcuts.poll(bindings);
        const bool desktopActivated = activated.test(GlobalShortcuts::desktopSlot);
        activated.reset(GlobalShortcuts::desktopSlot);
        const bool waylandScreenshot = window.takeScreenshotShortcut();
        if (keymapSettings && keymapSettings->isCapturing()) {
            return;
        }
        if (desktopActivated) {
            globalShortcuts.showDesktop(window.handles());
        }
#ifdef _WIN32
        for (std::size_t index = 0; index < std::size(windowCommands); ++index) {
            const auto shortcut = GlobalShortcuts::firstWindowSlot + index;
            if (activated.test(shortcut)) {
                if (manageWindows) {
                    ctx().events.push(MANAGE_FOREGROUND_WINDOW, windowCommands[index].second);
                }
                activated.reset(shortcut);
            }
        }
#endif
        if (activated.any() || waylandScreenshot) {
            openScreenshot();
        }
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
            sessionWindows.attach(trash, {"trash", ""});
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
        sessionWindows.activate(trash);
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
                appearance,
                sessionMode == SessionMode::LOGIN);
            settings->setDefaultKeyboardCloseEnabled(false);
            sessionWindows.attach(settings, {"settings", ""});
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
        sessionWindows.activate(settings);
    }

    void EtabliWindow::openKeymap(
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        if (!keymapSettings) {
            const auto saved = restoredState ? restoredState : windowStates.load({"keymap", ""});
            keymapSettings = std::make_shared<KeymapWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                saved ? saved->selection : std::string{},
                appearance);
            sessionWindows.attach(keymapSettings, {"keymap", ""}, {}, {}, source);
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
        sessionWindows.activate(keymapSettings);
        if (!keymapSettings->getFocusedWidget()) {
            keymapSettings->focusNextWidget();
        }
    }

    WindowState EtabliWindow::getSettingsCategoryState(const DesktopSettingsHomeWindow &category) {
        return {
            .rect = category.getRect(),
            .listView = category.isListView(),
            .zoom = category.getZoom(),
            .showHiddenFiles = category.showsHiddenFiles(),
            .scrollPosition = category.getScrollPosition(),
        };
    }

    template <
        class Window,
        class Create>
    void EtabliWindow::openSettingsCategory(
        std::shared_ptr<Window> &category,
        const WindowStateKey &key,
        std::optional<WindowState> restoredState,
        Create create,
        const SettingsWindowSource &source) {
        if (!category) {
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            category = create(saved);
            category->setDefaultKeyboardCloseEnabled(false);
            sessionWindows.attach(category, key, {}, {}, source);
            if (saved) {
                category->setScrollPosition(saved->scrollPosition);
            }
            const auto save = [this, key, &category](const auto &) {
                windowStates.save(key, getSettingsCategoryState(*category));
            };
            category->subscribe(ui::FloatingWindow::OnGeometryCommitted, category->id, save);
            category->subscribe(SETTINGS_VIEW_CHANGED, category->id, save);
            category->subscribe(ui::UIEvent::OnClose, category->id, [&category, save](const auto &event) {
                save(event);
                const auto closing = std::exchange(category, {});
                closing->close();
            });
        }
        sessionWindows.activate(category);
    }

    void EtabliWindow::openDesktopSettings(
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        openSettingsCategory(
            desktopSettingsHome,
            {"desktop_settings_home", ""},
            restoredState,
            [this](const auto &saved) {
                return std::make_shared<DesktopSettingsHomeWindow>(
                    getWorkspace(),
                    getInitialWindowRect(saved),
                    saved && saved->listView,
                    saved ? saved->zoom : 1.0f,
                    saved && saved->showHiddenFiles,
                    sessionMode != SessionMode::APPLICATION,
                    appearance,
                    sessionMode == SessionMode::LOGIN);
            },
            source);
    }

    void EtabliWindow::openHardwareSettings(
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        if (sessionMode != SessionMode::LOGIN) {
            return;
        }
        openSettingsCategory(
            hardwareSettingsHome,
            {"hardware_settings_home", ""},
            restoredState,
            [this](const auto &saved) {
                return std::make_shared<HardwareSettingsHomeWindow>(
                    getWorkspace(),
                    getInitialWindowRect(saved),
                    saved && saved->listView,
                    saved ? saved->zoom : 1.0f,
                    saved && saved->showHiddenFiles,
                    appearance);
            },
            source);
    }

    void EtabliWindow::openDefaultApplications(
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        if (!defaultApplications) {
            const auto &key = DefaultApplicationsWindow::STATE_KEY;
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            defaultApplications = std::make_shared<DefaultApplicationsWindow>(getWorkspace(), appearance, saved);
            try {
                sessionWindows.attach(defaultApplications, key, {}, {}, source);
            } catch (const std::exception &error) {
                defaultApplications->close();
                defaultApplications.reset();
                showErrorDialog(_T("etabli_default_applications"), error.what());
                return;
            }
            const auto save = [this](const auto &) {
                windowStates.save(DefaultApplicationsWindow::STATE_KEY, defaultApplications->getState());
            };
            defaultApplications->subscribe(ui::FloatingWindow::OnGeometryCommitted, defaultApplications->id, save);
            defaultApplications->subscribe(
                ui::UIEvent::OnClose,
                defaultApplications->id,
                [this, save](const auto &event) {
                    save(event);
                    const auto closing = std::exchange(defaultApplications, {});
                    closing->close();
                });
        }
        sessionWindows.activate(defaultApplications);
    }

    void EtabliWindow::openEtabliSettings(
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        if (!etabliSettings) {
            const WindowStateKey key{"etabli_settings", ""};
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            etabliSettings = std::make_shared<EtabliSettingsWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                appearance);
            sessionWindows.attach(etabliSettings, key, {}, {}, source);
            const auto save = [this, key](const auto &) { windowStates.save(key, getEtabliSettingsWindowState()); };
            etabliSettings->subscribe(
                EtabliSettingsWindow::OnClearWindowStates,
                etabliSettings->id,
                [this](const auto &) {
                    if (!windowStates.clear()) {
                        showErrorDialog(_T("etabli_clear_window_states"), _T("etabli_clear_window_states_failed"));
                    }
                });
            etabliSettings->subscribe(ui::FloatingWindow::OnGeometryCommitted, etabliSettings->id, save);
            etabliSettings->subscribe(ui::UIEvent::OnClose, etabliSettings->id, [this, save](const auto &event) {
                save(event);
                const auto closing = std::exchange(etabliSettings, {});
                closing->close();
            });
        }
        sessionWindows.activate(etabliSettings);
    }

    WindowState EtabliWindow::getEtabliSettingsWindowState() const { return {.rect = etabliSettings->getRect()}; }

    void EtabliWindow::openDesktopBarSettings(
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        if (!desktopBarSettings) {
            const WindowStateKey key{"desktop_bar_settings", ""};
            const auto saved = windowStates.load(key);
            const auto &geometry = restoredState ? restoredState : saved;
            const auto &preferences = saved ? saved : restoredState;
            desktopBarSettings = std::make_shared<DesktopBarSettingsWindow>(
                getWorkspace(),
                getInitialWindowRect(geometry),
                preferences ? preferences->desktopBar : DesktopBarConfiguration{},
                appearance);
            sessionWindows.attach(desktopBarSettings, key, {}, {}, source);
            const auto save = [this, key](const auto &) { windowStates.save(key, getDesktopBarSettingsWindowState()); };
            desktopBarSettings->subscribe(ui::FloatingWindow::OnGeometryCommitted, desktopBarSettings->id, save);
            desktopBarSettings->subscribe(
                ui::UIEvent::OnClose,
                desktopBarSettings->id,
                [this, save](const auto &event) {
                    save(event);
                    const auto closing = std::exchange(desktopBarSettings, {});
                    closing->close();
                });
        }
        sessionWindows.activate(desktopBarSettings);
    }

    WindowState EtabliWindow::getDesktopBarSettingsWindowState() const {
        return {.rect = desktopBarSettings->getRect(), .desktopBar = desktopBarSettings->getConfiguration()};
    }

    void EtabliWindow::openDisplaySettings(
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        if (sessionMode == SessionMode::APPLICATION) {
            return;
        }
        if (!displaySettings) {
            const WindowStateKey key{"display_settings", ""};
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            displaySettings = std::make_shared<DisplaySettingsWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                saved ? saved->selection : std::string{},
                appearance);
            sessionWindows.attach(displaySettings, key, {}, {}, source);
            const auto save = [this, key](const auto &) { windowStates.save(key, getDisplaySettingsWindowState()); };
            displaySettings->subscribe(ui::FloatingWindow::OnGeometryCommitted, displaySettings->id, save);
            displaySettings->subscribe(DisplaySettingsWindow::OnSelectionChanged, displaySettings->id, save);
            displaySettings->subscribe(ui::UIEvent::OnClose, displaySettings->id, [this, save](const auto &event) {
                save(event);
                const auto closing = std::exchange(displaySettings, {});
                closing->close();
            });
        }
        sessionWindows.activate(displaySettings);
    }

    void EtabliWindow::openInputSettings(
        std::optional<WindowState> restoredState,
        const SettingsWindowSource &source) {
        if (sessionMode != SessionMode::LOGIN) {
            return;
        }
        if (!inputSettings) {
            const WindowStateKey key{"input_settings", ""};
            const auto saved = restoredState ? restoredState : windowStates.load(key);
            inputSettings = std::make_shared<InputSettingsWindow>(
                getWorkspace(),
                getInitialWindowRect(saved),
                saved ? saved->selection : std::string{},
                appearance);
            sessionWindows.attach(inputSettings, key, {}, {}, source);
            const auto save = [this, key](const auto &) { windowStates.save(key, getInputSettingsWindowState()); };
            inputSettings->subscribe(ui::FloatingWindow::OnGeometryCommitted, inputSettings->id, save);
            inputSettings->subscribe(InputSettingsWindow::OnSelectionChanged, inputSettings->id, save);
            inputSettings->subscribe(ui::UIEvent::OnClose, inputSettings->id, [this, save](const auto &event) {
                save(event);
                const auto closing = std::exchange(inputSettings, {});
                closing->close();
            });
        }
        sessionWindows.activate(inputSettings);
    }

#ifdef _WIN32
    void EtabliWindow::updateDesktopWorkArea() {
        if (!windowManager) {
            return;
        }
        const auto height = window.getClientSize().height;
        const auto canvasHeight = desktop->getHeight();
        if (height > 0 && canvasHeight > 0.0f) {
            const auto barHeight = std::clamp(appearance.getLayout().statusBarHeight / canvasHeight, 0.0f, 1.0f);
            windowManager->updateDesktopWorkArea(
                static_cast<int>(std::ceil(height * barHeight)),
                desktopBarPosition == DesktopBarPosition::BOTTOM);
        }
    }
#endif

    void EtabliWindow::pollDisplaySettings() {
        const auto now = std::chrono::steady_clock::now();
        if (now < nextDisplayPoll || !displayWatcher->connected()) {
            return;
        }
        nextDisplayPoll = now + std::chrono::milliseconds{250};
        displayWatcher->poll(false);
        if (displayWatcher->takeNewDisplay()) {
            openDisplaySettings();
            if (displaySettings) {
                displaySettings->showNewDisplay();
            }
        }
    }

    WindowState EtabliWindow::getDisplaySettingsWindowState() const {
        return {.rect = displaySettings->getRect(), .selection = displaySettings->getSelection()};
    }

    WindowState EtabliWindow::getInputSettingsWindowState() const {
        return {.rect = inputSettings->getRect(), .selection = inputSettings->getSelection()};
    }

    void EtabliWindow::openSessionActionsSettings(std::optional<WindowState> restoredState) {
        if (!sessionActionsSettings) {
            const WindowStateKey key{"session_actions_settings", ""};
            const auto saved = windowStates.load(key);
            const auto &geometry = restoredState ? restoredState : saved;
            auto preferences = saved ? saved : restoredState;
            if (!preferences) {
                preferences = windowStates.load({"desktop_bar_settings", ""});
            }
            sessionActionsSettings = std::make_shared<SessionActionsSettingsWindow>(
                getWorkspace(),
                getInitialWindowRect(geometry),
                preferences ? preferences->desktopBar.sessionActions : SessionActionSelection{defaultSessionActionMask},
                saveExternalSession,
                appearance);
            sessionWindows.attach(sessionActionsSettings, key);
            const auto save = [this, key](const auto &) {
                windowStates.save(key, getSessionActionsSettingsWindowState());
            };
            sessionActionsSettings->subscribe(
                ui::FloatingWindow::OnGeometryCommitted,
                sessionActionsSettings->id,
                save);
            sessionActionsSettings->subscribe(DESKTOP_SESSION_ACTIONS_CHANGED, save);
            sessionActionsSettings->subscribe(SAVE_EXTERNAL_SESSION_CHANGED, [this, key](const auto &event) {
                saveExternalSession = event.payload;
                auto saved = windowStates.save(key, getSessionActionsSettingsWindowState());
                if (!saveExternalSession) {
                    applications.cancelExternalRestore();
                    saved = windowStates.clearExternalSession() && saved;
                }
                if (!saved) {
                    Log::warning("Could not store the external application session preference");
                    showErrorDialog(_T("etabli_save_session"), _T("etabli_save_session_failed"));
                }
            });
            sessionActionsSettings->subscribe(
                ui::UIEvent::OnClose,
                sessionActionsSettings->id,
                [this, save](const auto &event) {
                    save(event);
                    const auto closing = std::exchange(sessionActionsSettings, {});
                    closing->close();
                });
            if (restoredState && !saved) {
                ctx().events.push(DESKTOP_SESSION_ACTIONS_CHANGED, sessionActionsSettings->getActions());
            }
        }
        sessionWindows.activate(sessionActionsSettings);
    }

    WindowState EtabliWindow::getSessionActionsSettingsWindowState() const {
        return {
            .rect = sessionActionsSettings->getRect(),
            .desktopBar = {.sessionActions = sessionActionsSettings->getActions()},
            .saveExternalSession = sessionActionsSettings->savesExternalSession(),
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
            sessionWindows.attach(dateTimeSettings, key);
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
        sessionWindows.activate(dateTimeSettings);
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
        const auto barHeight = barWindow ? 0.0f : appearance.getLayout().statusBarHeight;
        return {
            0.0f,
            desktopBarPosition == DesktopBarPosition::BOTTOM ? barHeight : 0.0f,
            desktop->getWidth(),
            desktop->getHeight() - barHeight};
    }

    Rect EtabliWindow::getInitialWindowRect(const std::optional<WindowState> &saved) const {
        if (saved) {
            return saved->rect;
        }

        const auto &layout = appearance.getLayout();
        const auto windowCount = applications.getWindowCount() + directories.size() +
                                 static_cast<std::size_t>(settings != nullptr) +
                                 static_cast<std::size_t>(keymapSettings != nullptr) +
                                 static_cast<std::size_t>(calendar != nullptr) +
                                 static_cast<std::size_t>(logWindow != nullptr) +
                                 static_cast<std::size_t>(terminalWindow != nullptr) +
                                 static_cast<std::size_t>(screenshot != nullptr) +
                                 static_cast<std::size_t>(desktopSettingsHome != nullptr) +
                                 static_cast<std::size_t>(etabliSettings != nullptr) +
                                 static_cast<std::size_t>(dateTimeSettings != nullptr) +
                                 static_cast<std::size_t>(desktopBarSettings != nullptr) +
                                 static_cast<std::size_t>(volumesSettings != nullptr) +
                                 static_cast<std::size_t>(displaySettings != nullptr) +
                                 static_cast<std::size_t>(hardwareSettingsHome != nullptr) +
                                 static_cast<std::size_t>(powerSettings != nullptr) +
                                 static_cast<std::size_t>(lockScreenSettings != nullptr) +
                                 static_cast<std::size_t>(sessionActionsSettings != nullptr);
        const auto offset = static_cast<float>(windowCount) * layout.categoryCascadeOffset;
        auto rect = layout.categoryInitialRect;
        rect.x += offset;
        rect.y -= offset;
        return rect;
    }

    void EtabliWindow::openDirectory(
        const DirectoryRequest &request,
        std::optional<WindowState> restoredState) {
        if (!restoredState && request.roots.size() == 1) {
            try {
                const auto &path = request.initialDirectory ? *request.initialDirectory : request.roots.front();
                if (launchPreferredApplication(DIRECTORY_APPLICATION, fileDisplayName(path))) {
                    return;
                }
            } catch (const std::exception &error) {
                showErrorDialog(_T("etabli_default_applications_files"), error.what());
                return;
            }
        }
        const WindowStateKey locationKey{"location", std::string{directoryOrigin(request.id)}};
        const auto stateKey = request.roots.size() == 1 ? WindowStateStore::directoryKey(request.roots.front())
                                                        : locationKey;
        auto *source = request.sourceWindowId ? sessionWindows.find(*request.sourceWindowId) : nullptr;
        auto id = request.id;
        if (!restoredState) {
            for (const auto &[candidateId, directory] : directories) {
                const auto current = directory->getCurrentDirectory();
                if (!current) {
                    continue;
                }
                const auto matches = request.roots.size() == 1
                                         ? !current->empty() &&
                                               WindowStateStore::directoryKey(*current).key == stateKey.key
                                         : current->empty() && directoryOrigin(candidateId) == locationKey.key;
                if (matches) {
                    sessionWindows.activate(directory, source);
                    return;
                }
            }

            for (std::size_t instance = 2; directories.contains(id); ++instance) {
                id = std::format("instance/{}/{}", instance, request.id);
            }
        } else if (directories.contains(id)) {
            return;
        }

        const auto saved = restoredState ? restoredState : windowStates.load(stateKey);
        auto rect = getInitialWindowRect(saved);
        auto initialState = saved;
        const auto locationGeometry = restoredState ? std::nullopt
                                                    : windowStates.load(DirectoryWindow::nativeGeometryKey(stateKey));
        if (const auto &parent = request.parentState; !saved && parent) {
            rect.width = parent->rect.width;
            rect.height = parent->rect.height;
            initialState = WindowState{rect, parent->listView, parent->zoom, parent->showHiddenFiles};
        }
        const WindowStateKey columnStateKey{"directory_columns", id};
        const auto columnState = restoredState ? restoredState : windowStates.load(columnStateKey);
        const auto directory = std::make_shared<DirectoryWindow>(
            request.title,
            request.roots,
            getWorkspace(),
            rect,
            appearance,
            clipboard,
            windowStates,
            thumbnails,
            locationKey,
            columnStateKey,
            columnState.value_or(WindowState{}).directoryColumnWidths,
            request.initialDirectory,
            initialState);
        if (const auto origin = directoryOrigin(request.id); origin.starts_with("disk/")) {
            directoryVolumes.emplace(id, origin.substr(5));
        } else if (request.roots.size() == 1) {
            const StorageDevice *matched{};
            std::size_t longestMount{};
            for (const auto &disk : disks) {
                for (const auto &mount : disk.volumes) {
                    const auto relative = request.roots.front().lexically_relative(mount);
                    if (!relative.empty() && *relative.begin() != ".." && mount.native().size() > longestMount) {
                        matched = &disk;
                        longestMount = mount.native().size();
                    }
                }
            }
            if (matched) {
                directoryVolumes.emplace(id, matched->id);
            }
        }
        directories.emplace(id, directory);
        directory->setDefaultKeyboardCloseEnabled(false);
        sessionWindows.attach(
            directory,
            WindowStateKey{"location", id},
            restoredState || locationGeometry ? std::nullopt : request.parentClientSize,
            locationGeometry);
        directory->subscribe(ui::UIEvent::OnClose, directory->id, [this, id](const auto &) {
            const auto found = directories.find(id);
            if (found != directories.end()) {
                const auto closing = found->second;
                closing->saveState();
                directoryVolumes.erase(id);
                directories.erase(found);
                closing->close();
            }
        });
        sessionWindows.activate(directory, source);
    }

    void EtabliWindow::restoreWindowSession() {
        std::shared_ptr<ui::Window> focused;
        for (const auto &entry : windowStates.loadSession()) {
            const auto &id = entry.identity.key;
            if (entry.identity.kind == WindowStateStore::EXTERNAL_APPLICATION_SESSION_KIND) {
                if (saveExternalSession) {
                    applications.restoreExternalSession(entry);
                }
            } else if (
                entry.identity.kind == "application_launcher_editor" ||
                entry.identity.kind == "desktop_launcher_editor") {
                const auto editor = openLauncherEditor(
                    {entry.identity.kind == "application_launcher_editor", std::filesystem::path{entry.directory}},
                    entry.state);
                if (entry.focused && editor) {
                    focused = editor;
                }
            } else if (entry.identity.kind == CalendarWindow::STATE_KEY.kind) {
                openCalendar(entry.state);
                if (entry.focused) {
                    focused = calendar;
                }
            } else if (entry.identity.kind == LogWindow::STATE_KEY.kind) {
                openLog(entry.state);
                if (entry.focused) {
                    focused = logWindow;
                }
            } else if (entry.identity.kind == TerminalWindow::STATE_KEY.kind) {
                openTerminal(entry.state);
                if (entry.focused) {
                    focused = terminalWindow;
                }
            } else if (entry.identity.kind == "screenshot") {
                openScreenshot(entry.state);
                if (entry.focused) {
                    focused = screenshot;
                }
            } else if (entry.identity.kind == "settings") {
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
            } else if (entry.identity.kind == DefaultApplicationsWindow::STATE_KEY.kind) {
                openDefaultApplications(entry.state);
                if (entry.focused) {
                    focused = defaultApplications;
                }
            } else if (entry.identity.kind == "etabli_settings") {
                openEtabliSettings(entry.state);
                if (entry.focused) {
                    focused = etabliSettings;
                }
            } else if (entry.identity.kind == "desktop_settings_home") {
                openDesktopSettings(entry.state);
                if (entry.focused) {
                    focused = desktopSettingsHome;
                }
            } else if (entry.identity.kind == "hardware_settings_home") {
                openHardwareSettings(entry.state);
                if (entry.focused) {
                    focused = hardwareSettingsHome;
                }
            } else if (entry.identity.kind == "power_settings") {
                openIdleSettings(powerSettings, {"power_settings", ""}, entry.state);
                if (entry.focused) {
                    focused = powerSettings;
                }
            } else if (entry.identity.kind == "lock_screen_settings") {
                openIdleSettings(lockScreenSettings, {"lock_screen_settings", ""}, entry.state);
                if (entry.focused) {
                    focused = lockScreenSettings;
                }
            } else if (entry.identity.kind == "display_settings") {
                openDisplaySettings(entry.state);
            } else if (entry.identity.kind == "input_settings") {
                openInputSettings(entry.state);
                if (entry.focused) {
                    focused = displaySettings;
                }
            } else if (entry.identity.kind == "volumes_settings") {
                openVolumesSettings(entry.state);
                if (entry.focused) {
                    focused = volumesSettings;
                }
            } else if (entry.identity.kind == "desktop_bar_settings") {
                openDesktopBarSettings(entry.state);
                if (entry.focused) {
                    focused = desktopBarSettings;
                }
            } else if (entry.identity.kind == "session_actions_settings") {
                openSessionActionsSettings(entry.state);
                if (entry.focused) {
                    focused = sessionActionsSettings;
                }
            } else if (entry.identity.kind == "desktop_settings") {
                openDateTimeSettings(entry.state);
                if (entry.focused) {
                    focused = dateTimeSettings;
                }
            } else if (entry.identity.kind == Applications::SESSION_KIND) {
                const auto restored = applications.restore(entry);
                if (entry.focused && restored) {
                    focused = restored;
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
                const auto origin = directoryOrigin(id);
                if (origin == "home" && !homeDirectory.empty() && !directory.empty()) {
                    openDirectory({id, _T("etabli_home"), {homeDirectory}, std::move(directory)}, entry.state);
                } else if (origin.starts_with("directory/") && !directory.empty()) {
                    const auto rootKey = origin.substr(std::string_view{"directory/"}.size());
                    const auto root = std::filesystem::path{std::u8string{rootKey.begin(), rootKey.end()}};
                    const auto name = root.filename();
                    openDirectory(
                        {id, fileDisplayName(name.empty() ? root : name), {root}, std::move(directory)},
                        entry.state);
                } else if (origin.starts_with("disk/")) {
                    const auto disk = std::ranges::find(disks, origin.substr(5), &StorageDevice::id);
                    if (disk != disks.end() && !disk->volumes.empty()) {
                        openDirectory({id, disk->name, disk->volumes, std::move(directory)}, entry.state);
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
            sessionWindows.activate(focused);
        }
    }

    bool EtabliWindow::saveWindowSession() const {
        sessionWindows.saveGeometry();
        const auto focused = logoutDialog ? logoutPreviousFocus.lock() : sessionWindows.getFocused();
        std::vector<SessionWindow> session;
        session.reserve(applications.getWindowCount() + directories.size());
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
                        .directoryColumnWidths = directory->getColumnWidths(),
                    },
                    directory == focused,
                });
            }
        }
        applications.appendSession(session, focused);
        if (saveExternalSession) {
            applications.appendExternalSession(session);
        }
        for (const auto &[identity, pending] : launcherEditors) {
            const auto &[request, editor] = pending;
            const auto &[application, path] = identity;
            const auto kind = application ? "application_launcher_editor" : "desktop_launcher_editor";
            const auto fields = editor->getFields();
            const auto position = request.position.value_or(Point2D{});
            std::ostringstream draft;
            draft << std::quoted(request.id) << ' ' << request.position.has_value() << ' ' << position.x << ' '
                  << position.y << ' ' << std::quoted(fields.name) << ' ' << std::quoted(fields.comment) << ' '
                  << std::quoted(fields.target) << ' ' << std::quoted(fields.arguments) << ' '
                  << std::quoted(fields.directory) << ' ' << std::quoted(fields.icon) << ' '
                  << fields.startupNotification << ' ' << fields.terminal << ' ' << fields.iconIndex;
            session.push_back(
                {{kind, fileDisplayName(path)},
                 path.generic_u8string(),
                 {.rect = editor->getRect(), .selection = std::move(draft).str()},
                 editor == focused});
        }
        if (calendar) {
            const auto state = calendar->getState();
            windowStates.save(CalendarWindow::STATE_KEY, state);
            session.push_back({CalendarWindow::STATE_KEY, {}, state, calendar == focused});
        }
        if (logWindow) {
            const auto state = logWindow->getState();
            windowStates.save(LogWindow::STATE_KEY, state);
            session.push_back({LogWindow::STATE_KEY, {}, state, logWindow == focused});
        }
        if (terminalWindow) {
            const auto state = terminalWindow->getState();
            windowStates.save(TerminalWindow::STATE_KEY, state);
            session.push_back({TerminalWindow::STATE_KEY, {}, state, terminalWindow == focused});
        }
        if (screenshot) {
            const auto state = getScreenshotState();
            windowStates.save({"screenshot", ""}, state);
            session.push_back({{"screenshot", ""}, {}, state, screenshot == focused});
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
        if (defaultApplications) {
            const auto &key = DefaultApplicationsWindow::STATE_KEY;
            const auto state = defaultApplications->getState();
            windowStates.save(key, state);
            session.push_back({key, {}, state, defaultApplications == focused});
        }
        if (etabliSettings) {
            const auto state = getEtabliSettingsWindowState();
            windowStates.save({"etabli_settings", ""}, state);
            session.push_back({{"etabli_settings", ""}, {}, state, etabliSettings == focused});
        }
        if (desktopSettingsHome) {
            const auto state = getSettingsCategoryState(*desktopSettingsHome);
            windowStates.save({"desktop_settings_home", ""}, state);
            session.push_back({{"desktop_settings_home", ""}, {}, state, desktopSettingsHome == focused});
        }
        if (hardwareSettingsHome) {
            const auto state = getSettingsCategoryState(*hardwareSettingsHome);
            windowStates.save({"hardware_settings_home", ""}, state);
            session.push_back({{"hardware_settings_home", ""}, {}, state, hardwareSettingsHome == focused});
        }
        if (powerSettings) {
            const WindowState state{.rect = powerSettings->getRect()};
            windowStates.save({"power_settings", ""}, state);
            session.push_back({{"power_settings", ""}, {}, state, powerSettings == focused});
        }
        if (lockScreenSettings) {
            const WindowState state{.rect = lockScreenSettings->getRect()};
            windowStates.save({"lock_screen_settings", ""}, state);
            session.push_back({{"lock_screen_settings", ""}, {}, state, lockScreenSettings == focused});
        }
        if (displaySettings) {
            const auto state = getDisplaySettingsWindowState();
            windowStates.save({"display_settings", ""}, state);
            session.push_back({{"display_settings", ""}, {}, state, displaySettings == focused});
        }
        if (inputSettings) {
            const auto state = getInputSettingsWindowState();
            windowStates.save({"input_settings", ""}, state);
            session.push_back({{"input_settings", ""}, {}, state, inputSettings == focused});
        }
        if (volumesSettings) {
            const auto state = getVolumesSettingsState();
            windowStates.save({"volumes_settings", ""}, state);
            session.push_back({{"volumes_settings", ""}, {}, state, volumesSettings == focused});
        }
        if (desktopBarSettings) {
            const auto state = getDesktopBarSettingsWindowState();
            windowStates.save({"desktop_bar_settings", ""}, state);
            session.push_back({{"desktop_bar_settings", ""}, {}, state, desktopBarSettings == focused});
        }
        if (sessionActionsSettings) {
            const auto state = getSessionActionsSettingsWindowState();
            windowStates.save({"session_actions_settings", ""}, state);
            session.push_back({{"session_actions_settings", ""}, {}, state, sessionActionsSettings == focused});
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
        return windowStates.saveSession(session);
    }
}
