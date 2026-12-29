export module etabli.app.window;

import std;
import etabli.app.settings_home_window;
import etabli.app.desktop_settings_home_window;
import etabli.app.desktop_settings_window;
import etabli.app.keymap_window;
import etabli.window_event;
import etabli.app.directory_window;
import etabli.app.file_operations;
import etabli.app.trash_window;
import etabli.app.events;
import etabli.app.storage_devices;
import etabli.app.window_state_store;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.preferences_store;
import etabli.ui.core;
import etabli.app.category_window;
import etabli.app.theme;
import etabli.app.tool_catalog;

export namespace etabli {
    class EtabliWindow {
    public:
        EtabliWindow(
            const NativeWindowConfiguration &configuration,
            const ToolCatalog &catalog,
            const theme::Theme &appearance);

        NativeWindow &getNativeWindow() { return window; }

    private:
        WindowStateStore windowStates;
        const PreferencesStore favoritePreferences{"etabli", "application-favorites.json"};
        std::vector<std::string> applicationFavorites;
        const ToolCatalog &catalog;
        const theme::Theme &appearance;
        NativeWindow window;
        std::shared_ptr<ui::Window> desktop;
        std::list<std::shared_ptr<CategoryWindow>> categories;
        std::vector<StorageDevice> disks;
        std::filesystem::path homeDirectory;
        FileClipboard clipboard;
        std::map<std::string, std::shared_ptr<DirectoryWindow>, std::less<>> directories;
        std::shared_ptr<SettingsHomeWindow> settings;
        std::shared_ptr<TrashWindow> trash;
        std::shared_ptr<KeymapWindow> keymapSettings;
        std::shared_ptr<DesktopSettingsHomeWindow> desktopSettingsHome;
        std::shared_ptr<DesktopSettingsWindow> dateTimeSettings;
        std::unordered_set<KeyCode> capturedKeys;
        EventSubscriptions subscriptions;

        void loadApplicationFavorites();
        void setApplicationFavorite(const ApplicationFavoriteRequest &request);
        void openTrash(std::optional<WindowState> restoredState = {});
        void openSettings(std::optional<WindowState> restoredState = {});
        void openKeymap(std::optional<WindowState> restoredState = {});
        void openDesktopSettings(std::optional<WindowState> restoredState = {});
        void openDateTimeSettings(std::optional<WindowState> restoredState = {});
        WindowState getDesktopSettingsHomeState() const;
        WindowState getDateTimeSettingsWindowState() const;
        WindowState getSettingsWindowState() const;
        WindowState getKeymapWindowState() const;
        void createDesktopIcons();
        Rect getWorkspace() const;
        Rect getInitialWindowRect(const std::optional<WindowState> &saved) const;
        void openDirectory(
            const DirectoryRequest &request,
            std::optional<WindowState> restoredState = {});
        void openCategory(
            const std::string &id,
            std::optional<WindowState> restoredState = {});
        void activateCategory(std::string_view id);
        void closeCategory(const std::string &id);
        void saveCategoryState(const CategoryWindow &category) const;
        void restoreWindowSession();
        void saveWindowSession() const;
    };
}
