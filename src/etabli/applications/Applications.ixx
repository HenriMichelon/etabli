export module etabli.app.applications;

import std;
import etabli.app.applications.category_window;
import etabli.app.applications.events;
import etabli.app.applications.tool_catalog;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.directory_watcher;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.app.session_windows;
import etabli.preferences_store;
import etabli.ui.core;

export namespace etabli {
    class Applications {
    public:
        static constexpr std::string_view SESSION_KIND = "category";

        Applications(
            SessionWindows &windows,
            const WindowStateStore &windowStates,
            const theme::Theme &appearance,
            std::function<Rect()> getWorkspace,
            std::function<Rect(const std::optional<WindowState> &)> getInitialWindowRect);

        std::size_t getWindowCount() const { return categories.size(); }
        std::shared_ptr<ui::Window> restore(const SessionWindow &entry);
        void appendSession(
            std::vector<SessionWindow> &session,
            const std::shared_ptr<ui::Window> &focused) const;

    private:
        SessionWindows &windows;
        const WindowStateStore &windowStates;
        const theme::Theme &appearance;
        const std::function<Rect()> getWorkspace;
        const std::function<Rect(const std::optional<WindowState> &)> getInitialWindowRect;
        ToolCatalog catalog;
        const std::vector<std::filesystem::path> catalogDirectories{ToolCatalog::getWatchDirectories()};
        std::map<std::pair<std::filesystem::path, bool>, std::unique_ptr<DirectoryWatcher>> catalogWatchers;
        const PreferencesStore favoritePreferences{"etabli", "application-favorites.json"};
        std::vector<std::string> applicationFavorites;
        std::list<std::shared_ptr<CategoryWindow>> categories;
        std::optional<std::chrono::steady_clock::time_point> waitCursorDeadline;
        EventSubscriptions subscriptions;

        void updateCatalogWatchers();
        void refreshCatalog();
        void loadApplicationFavorites();
        void setApplicationFavorite(const ApplicationFavoriteRequest &request);
        void launch(const std::string &id);
        void showWaitCursor();
        void clearWaitCursor();
        std::shared_ptr<ui::Window> openCategory(
            const std::string &id,
            std::optional<WindowState> restoredState = {},
            NativeWindow *source = nullptr);
        void activateCategory(
            std::string_view id,
            NativeWindow *source = nullptr);
        void closeCategory(const std::string &id);
        WindowState getCategoryState(const CategoryWindow &category) const;
        void saveCategoryState(const CategoryWindow &category) const;
    };
}
