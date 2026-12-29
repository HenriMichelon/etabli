export module etabli.workbench.events;

import std;
import etabli.event_manager;

export namespace etabli::workbench {
    struct LaunchFailure {
        std::string label;
        std::string reason;
    };

    inline constexpr Event<> DESKTOP_ICON_ACTIVATED{};
    inline constexpr Event<std::string> LAUNCH_TOOL{};
    inline constexpr Event<std::string> OPEN_CATEGORY{};
    inline constexpr Event<std::string> ACTIVATE_CATEGORY{};
    inline constexpr Event<std::string> CLOSE_CATEGORY{};
    inline constexpr Event<LaunchFailure> TOOL_LAUNCH_FAILED{};
    inline constexpr Event<> TOOL_LAUNCHED{};
    inline constexpr Event<> QUIT{};
}
