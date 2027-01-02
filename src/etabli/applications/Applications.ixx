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

export module etabli.app.applications;

import std;
import etabli.ui.floating_window;
import etabli.app.applications.category_window;
import etabli.app.applications.events;
import etabli.app.applications.tool_catalog;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.directory_watcher;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.running_applications;
import etabli.app.session_windows;
import etabli.app.preferences;
import etabli.ui.core;
import etabli.ui.tooltip;

export namespace etabli {
    class Applications {
    public:
        static constexpr std::string_view SESSION_KIND = "category";

        void appendExternalSession(std::vector<SessionWindow> &session) const;
        void restoreExternalSession(const SessionWindow &entry);
        void cancelExternalRestore();

        Applications(
            NativeWindow &desktop,
            SessionWindows &windows,
            const WindowStateStore &windowStates,
            const theme::Theme &appearance,
            ui::TooltipManager &tooltips,
            std::function<Rect()> getWorkspace,
            std::function<Rect(const std::optional<WindowState> &)> getInitialWindowRect);

        std::size_t getWindowCount() const { return categories.size(); }
        std::shared_ptr<ui::Window> restore(const SessionWindow &entry);
        void appendSession(
            std::vector<SessionWindow> &session,
            const std::shared_ptr<ui::Window> &focused) const;

    private:
        struct ExternalLaunch {
            std::vector<std::string> applicationIds;
            std::set<std::uint32_t> processIds;
        };

        struct PendingLaunch {
            std::string id;
            std::string label;
            std::future<ExternalLaunch> result;
        };

        struct ExternalRestore {
            std::vector<SessionWindow> windows;
            std::optional<std::size_t> launchesRemaining;
            std::chrono::steady_clock::time_point nextLaunch{};
            std::optional<PendingLaunch> pendingLaunch;
        };

        NativeWindow &desktop;
        SessionWindows &windows;
        const WindowStateStore &windowStates;
        const theme::Theme &appearance;
        ui::TooltipManager &tooltips;
        const std::function<Rect()> getWorkspace;
        const std::function<Rect(const std::optional<WindowState> &)> getInitialWindowRect;
        ToolCatalog catalog;
        std::future<ToolCatalog> catalogLoad;
        bool catalogReady{false};
        bool catalogReloadRequested{true};
        const std::vector<std::filesystem::path> catalogDirectories{ToolCatalog::getWatchDirectories()};
        std::map<std::pair<std::filesystem::path, bool>, std::unique_ptr<DirectoryWatcher>> catalogWatchers;
        const EtabliPreferences preferences;
        std::vector<std::string> applicationFavorites;
        std::list<std::shared_ptr<CategoryWindow>> categories;
        std::optional<std::chrono::steady_clock::time_point> waitCursorDeadline;
        std::map<std::string, ExternalLaunch> externalLaunches;
        std::list<PendingLaunch> pendingLaunches;
        std::map<std::string, ExternalRestore> externalRestores;
        std::vector<SessionWindow> pendingExternalRestores;
        std::set<std::uint64_t> restoredWindowIds;
        std::chrono::steady_clock::time_point nextExternalPoll{};
        std::chrono::steady_clock::time_point externalRestoreDeadline{};
        EventSubscriptions subscriptions;

        std::optional<PendingLaunch> launchExternal(
            const DesktopEntry &entry,
            bool elevated = false);
        bool finishExternalLaunch(PendingLaunch &pending);
        void reportLaunchFailure(
            const std::string &id,
            const std::string &label,
            const std::exception &error);
        void updateExternalLaunches();
        void updateExternalRestore();
        static int getExternalMatch(
            const ExternalLaunch &launch,
            const ExternalApplicationWindow &window);

        void updateCatalogWatchers();
        void refreshCatalog();
        void loadApplicationFavorites();
        void setApplicationFavorite(const ApplicationFavoriteRequest &request);
        void launch(
            const std::string &id,
            bool elevated = false);
        void showWaitCursor();
        void clearWaitCursor();
        std::shared_ptr<ui::Window> openCategory(
            const std::string &id,
            std::optional<WindowState> restoredState = {},
            NativeWindow *source = nullptr,
            const std::shared_ptr<ui::FloatingWindow> &replaceSource = {});
        void activateCategory(
            std::string_view id,
            NativeWindow *source = nullptr);
        void closeCategory(const std::string &id);
        WindowState getCategoryState(const CategoryWindow &category) const;
        void saveCategoryState(const CategoryWindow &category) const;
    };
}
