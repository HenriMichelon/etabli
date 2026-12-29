export module etabli.app.events;

import std;
import etabli.event_manager;

export namespace etabli {
    struct LaunchFailure {
        std::string label;
        std::string reason;
    };

    inline constexpr Event<std::string> LAUNCH_TOOL{};
    inline constexpr Event<std::string> OPEN_CATEGORY{};
    inline constexpr Event<LaunchFailure> TOOL_LAUNCH_FAILED{};
    inline constexpr Event<> TOOL_LAUNCHED{};
    inline constexpr Event<> QUIT{};
}
