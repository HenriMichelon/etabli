export module etabli.app.events;

import std;
import etabli.app.window_state_store;
import etabli.event_manager;

export namespace etabli {
    struct DirectoryRequest {
        std::string id;
        std::string title;
        std::vector<std::filesystem::path> roots;
        std::optional<std::filesystem::path> initialDirectory{};
        std::optional<WindowState> parentState{};
    };

    struct LaunchFailure {
        std::string label;
        std::string reason;
    };

    struct ApplicationFavoriteRequest {
        std::string id;
        bool favorite;
    };

    inline constexpr Event<ApplicationFavoriteRequest> SET_APPLICATION_FAVORITE{};
    inline constexpr Event<std::string> APPLICATION_FAVORITES_SAVE_FAILED{};
    inline constexpr Event<> APPLICATION_FAVORITES_SAVED{};
    inline constexpr Event<std::string> LAUNCH_TOOL{};
    inline constexpr Event<std::string> OPEN_CATEGORY{};
    inline constexpr Event<DirectoryRequest> OPEN_DIRECTORY{};
    inline constexpr Event<LaunchFailure> TOOL_LAUNCH_FAILED{};
    inline constexpr Event<> TOOL_LAUNCHED{};
    inline constexpr Event<> OPEN_TRASH{};
    inline constexpr Event<> OPEN_SETTINGS{};
    inline constexpr Event<> OPEN_KEYMAP{};
    inline constexpr Event<> OPEN_DESKTOP_SETTINGS{};
    inline constexpr Event<> OPEN_DATE_TIME_SETTINGS{};
    inline constexpr Event<std::string> DESKTOP_DATE_FORMAT_CHANGED{};
    inline constexpr Event<std::string> DESKTOP_TIME_FORMAT_CHANGED{};
    inline constexpr Event<> QUIT{};
    inline constexpr Event<> CATEGORY_VIEW_CHANGED{};
    inline constexpr Event<> SETTINGS_VIEW_CHANGED{};
}
