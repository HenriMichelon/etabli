export module etabli.app.applications.events;

import std;
import etabli.event_manager;

export namespace etabli {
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
    inline constexpr Event<LaunchFailure> TOOL_LAUNCH_FAILED{};
    inline constexpr Event<> TOOL_LAUNCHED{};
    inline constexpr Event<> CATEGORY_VIEW_CHANGED{};
}
