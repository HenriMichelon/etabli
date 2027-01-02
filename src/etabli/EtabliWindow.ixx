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

export module etabli.app.window;

import std;
import etabli.app.thumbnail_cache;
import etabli.app.calendar_window;
import etabli.app.log_window;
import etabli.app.terminal_window;
import etabli.app.launcher_editor;
import etabli.app.launcher_file;
import etabli.app.desktop_shortcut;
#ifdef __linux__
import etabli.app.file_chooser_portal;
#endif
#ifdef ETABLI_SESSION_LOCK
import etabli.lock;
#endif
#ifdef ETABLI_POLKIT_AGENT
import etabli.app.authentication_agent;
import etabli.app.authentication_dialog;
#endif
import etabli.app.applications;
import etabli.ui.tooltip;
import etabli.app.desktop_bar;
import etabli.app.desktop_bar_item;
#ifdef _WIN32
import etabli.window_manager;
#endif
import etabli.app.settings_home_window;
import etabli.app.default_applications_window;
import etabli.app.session_windows;
import etabli.app.global_shortcuts;
import etabli.screenshot.capture;
import etabli.screenshot.selection_window;
import etabli.screenshot.window;
import etabli.app.desktop_settings_home_window;
import etabli.app.hardware_settings_home_window;
import etabli.app.power_settings_window;
import etabli.app.lock_screen_settings_window;
import etabli.app.etabli_settings_window;
import etabli.app.desktop_bar_settings_window;
import etabli.app.display_settings_window;
import etabli.app.input_settings_window;
import etabli.app.desktop_settings_window;
import etabli.app.logout_dialog;
import etabli.app.session_actions;
import etabli.app.session_actions_settings_window;
import etabli.app.keymap_window;
import etabli.window_event;
import etabli.app.directory_window;
import etabli.app.file_operations;
import etabli.app.trash_window;
import etabli.app.events;
import etabli.directory_watcher;
import etabli.app.storage_devices;
import etabli.app.volumes_settings_window;
import etabli.ui.panel;
import etabli.app.window_state_store;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.platform.wayland.display_settings;
import etabli.main_loop;
import etabli.ui.core;
import etabli.app.theme;

export namespace etabli {
    class EtabliWindow {
    public:
        EtabliWindow(
            const NativeWindowConfiguration &configuration,
            const theme::Theme &appearance,
            SessionMode sessionMode);

        ~EtabliWindow();

        int run(
            MainLoop &mainLoop,
            const std::function<bool()> &isInterrupted);
        NativeWindow &getNativeWindow() { return window; }
        bool saveWindowSession() const;

    private:
        WindowStateStore windowStates;
        ThumbnailCache thumbnails;
        const theme::Theme &appearance;
        const SessionMode sessionMode;
#ifdef ETABLI_SESSION_LOCK
        std::unique_ptr<Lock> lockScreen;
        std::chrono::steady_clock::time_point nextLockConnection{};
#endif
        ui::TooltipManager tooltips;
        NativeWindow window;
        std::unique_ptr<NativeWindow> barWindow;
        SessionWindows sessionWindows;
        Applications applications;
        std::shared_ptr<ui::Window> desktop;
#ifdef __linux__
        std::unique_ptr<FileChooserPortal> fileChooserPortal;
#endif
        std::shared_ptr<DesktopBar> desktopBar;
        DesktopBarPosition desktopBarPosition{DesktopBarPosition::TOP};
#ifdef _WIN32
        std::optional<WindowManager> windowManager;
#endif
        std::vector<StorageDevice> disks;
        std::map<std::string, bool> volumeVisibility;
        std::shared_ptr<ui::Panel> desktopIcons;
        std::vector<ui::TooltipManager::HoverRegistration> desktopIconTooltips;
#ifdef __linux__
        std::chrono::steady_clock::time_point nextVolumePoll{};
        std::set<std::string> volumesMounting;
        std::shared_ptr<bool> volumeMountLifetime{std::make_shared<bool>()};
#endif
        std::filesystem::path homeDirectory;
        std::map<std::pair<bool, std::filesystem::path>, std::pair<LauncherRequest, std::shared_ptr<LauncherEditor>>>
            launcherEditors;
        std::vector<std::shared_ptr<NativeWindow>> launcherChooserWindows;
        std::filesystem::path shortcutDirectory;
        std::unique_ptr<DirectoryWatcher> shortcutWatcher;
        FileClipboard clipboard;
        std::map<std::string, std::shared_ptr<DirectoryWindow>, std::less<>> directories;
        std::map<std::string, std::string, std::less<>> directoryVolumes;
        std::shared_ptr<SettingsHomeWindow> settings;
        std::shared_ptr<TrashWindow> trash;
        GlobalShortcuts globalShortcuts;
        std::shared_ptr<CalendarWindow> calendar;
        std::shared_ptr<LogWindow> logWindow;
        std::shared_ptr<TerminalWindow> terminalWindow;
        std::shared_ptr<ScreenshotWindow> screenshot;
        std::shared_ptr<ScreenshotSelectionWindow> screenshotSelection;
        std::optional<ScreenshotOptions> pendingScreenshot;
        std::optional<ScreenshotRegion> pendingScreenshotRegion;
        std::chrono::steady_clock::time_point screenshotReadyAt;
        std::jthread screenshotWorker;
        std::future<ScreenshotResult> screenshotResult;
        std::filesystem::path screenshotPath;
        std::shared_ptr<KeymapWindow> keymapSettings;
        std::shared_ptr<DesktopSettingsHomeWindow> desktopSettingsHome;
        std::shared_ptr<EtabliSettingsWindow> etabliSettings;
        std::shared_ptr<DefaultApplicationsWindow> defaultApplications;
        std::shared_ptr<DesktopSettingsWindow> dateTimeSettings;
        std::shared_ptr<DesktopBarSettingsWindow> desktopBarSettings;
        std::shared_ptr<VolumesSettingsWindow> volumesSettings;
        std::shared_ptr<DisplaySettingsWindow> displaySettings;
        std::shared_ptr<InputSettingsWindow> inputSettings;
        std::shared_ptr<HardwareSettingsHomeWindow> hardwareSettingsHome;
        std::shared_ptr<PowerSettingsWindow> powerSettings;
        std::shared_ptr<LockScreenSettingsWindow> lockScreenSettings;
        std::unique_ptr<WaylandDisplaySettings> displayWatcher;
        std::chrono::steady_clock::time_point nextDisplayPoll;
        std::shared_ptr<SessionActionsSettingsWindow> sessionActionsSettings;
        std::shared_ptr<LogoutDialog> logoutDialog;
        std::optional<Rect> logoutPopupAnchor;
        std::weak_ptr<ui::Window> logoutPreviousFocus;
        std::future<std::vector<SessionAction>> sessionActions;
        std::future<std::optional<std::string>> sessionActionResult;
        bool skipAutomaticSessionSave{};
        bool saveExternalSession{};
        std::unordered_set<KeyCode> capturedKeys;
        EventSubscriptions subscriptions;
#ifdef ETABLI_POLKIT_AGENT
        std::unique_ptr<AuthenticationAgent> authenticationAgent;
        std::shared_ptr<AuthenticationDialog> authenticationDialog;

        void pollAuthentication();
#endif

        void openLogoutDialog(const std::optional<Rect> &anchor);
        void closeLogoutDialog();
        void showLogoutPopup(
            const std::vector<SessionAction> &actions,
            theme::Size size);
        void requestSessionAction(SessionAction action);
        void updateLogoutDialog();
        void showErrorDialog(
            const std::string &title,
            const std::string &message,
            const ui::Window *parent = nullptr);
        void openCalendar(std::optional<WindowState> restoredState = std::nullopt);
        void closeCalendar();
        void openLog(std::optional<WindowState> restoredState = std::nullopt);
        void closeLog();
        void openTerminal(std::optional<WindowState> restoredState = std::nullopt);
        void closeTerminal();
        void openScreenshot(
            std::optional<WindowState> restoredState = {},
            std::filesystem::path image = {},
            bool failed = false);
        void closeScreenshot();
        WindowState getScreenshotState() const;
        void updateScreenshotCapture();
        void openScreenshotSelection(
            ScreenshotRegion desktop,
            std::optional<std::vector<ScreenshotRegion>> targets);
        void closeScreenshotSelection();
        void updateGlobalShortcuts();
        void openTrash(std::optional<WindowState> restoredState = {});
        void openSettings(std::optional<WindowState> restoredState = {});
        void openKeymap(
            std::optional<WindowState> restoredState = {},
            const SettingsWindowSource &source = {});
        void openDesktopSettings(
            std::optional<WindowState> restoredState = {},
            const SettingsWindowSource &source = {});
        void openDesktopBarSettings(
            std::optional<WindowState> restoredState = {},
            const SettingsWindowSource &source = {});
        WindowState getDesktopBarSettingsWindowState() const;
        void openDisplaySettings(
            std::optional<WindowState> restoredState = {},
            const SettingsWindowSource &source = {});
        void openInputSettings(
            std::optional<WindowState> restoredState = {},
            const SettingsWindowSource &source = {});
        void openHardwareSettings(
            std::optional<WindowState> restoredState = {},
            const SettingsWindowSource &source = {});
        static WindowState getSettingsCategoryState(const DesktopSettingsHomeWindow &category);
        template <
            class Window,
            class Create>
        void openSettingsCategory(
            std::shared_ptr<Window> &category,
            const WindowStateKey &key,
            std::optional<WindowState> restoredState,
            Create create,
            const SettingsWindowSource &source);
        template <class Window>
        void openIdleSettings(
            std::shared_ptr<Window> &settings,
            const WindowStateKey &key,
            std::optional<WindowState> restoredState = {},
            const SettingsWindowSource &source = {});
        void pollDisplaySettings();
#ifdef _WIN32
        void updateDesktopWorkArea();
#endif
        WindowState getDisplaySettingsWindowState() const;
        WindowState getInputSettingsWindowState() const;
        void openSessionActionsSettings(std::optional<WindowState> restoredState = {});
        WindowState getSessionActionsSettingsWindowState() const;
        void openDateTimeSettings(std::optional<WindowState> restoredState = {});
        std::shared_ptr<LauncherEditor> openLauncherEditor(
            const LauncherRequest &request,
            std::optional<WindowState> restoredState = {});
        bool saveLauncher(
            const LauncherRequest &request,
            LauncherFields fields);
        void openLauncherFile(
            const std::filesystem::path &file,
            const LauncherFields &fields);
        void openDefaultApplications(
            std::optional<WindowState> restoredState,
            const SettingsWindowSource &source = {});
        void openEtabliSettings(
            std::optional<WindowState> restoredState = {},
            const SettingsWindowSource &source = {});
        WindowState getEtabliSettingsWindowState() const;
        WindowState getDateTimeSettingsWindowState() const;
        WindowState getSettingsWindowState() const;
        WindowState getKeymapWindowState() const;
        void createDesktopIcons();
        void createDesktopShortcuts(const DesktopShortcutRequest &request);
        void openDesktopShortcut(const DesktopShortcut &shortcut);
        void startDesktopShortcutWatcher();
        void pollDesktopShortcuts();
        void refreshStorageDevices();
        void openVolumesSettings(
            std::optional<WindowState> restoredState = {},
            const SettingsWindowSource &source = {});
        WindowState getVolumesSettingsState() const;
        Rect getWorkspace() const;
        Rect getInitialWindowRect(const std::optional<WindowState> &saved) const;
        void openDirectory(
            const DirectoryRequest &request,
            std::optional<WindowState> restoredState = {});
        void restoreWindowSession();
    };
}
