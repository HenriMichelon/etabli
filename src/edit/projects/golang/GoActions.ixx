export module etabli.edit.projects.golang.actions;

import std;
import etabli.edit.events;
import etabli.edit.projects.golang.helper;
import etabli.event_manager;

export namespace etabli::edit {
    struct GoCommandState {
        std::string name;
        bool running{};
        bool stopping{};
        bool reloadEnabled{};
    };

    struct GoToolbarState {
        std::vector<GoCommandState> commands;
        std::string selection;
        bool discovering{};
        bool discoveryFailed{};
        bool canLaunch{};
        std::string stopTarget;
        bool commandLocked{};
        bool canRunFile{};
    };

    struct GoOutputLine {
        std::string name;
        LogMessage message;
    };

    struct GoCommandExit {
        std::string name;
        int code;
    };

    inline constexpr Event<> GO_REQUEST_STATE;
    inline constexpr Event<GoDiscovery> GO_DISCOVERY_FINISHED;
    inline constexpr Event<GoToolbarState> GO_STATE_CHANGED;
    inline constexpr Event<std::string> GO_SELECT_COMMAND;
    inline constexpr Event<std::string> GO_RUN;
    inline constexpr Event<std::string> GO_DEBUG;
    inline constexpr Event<std::string> GO_STOP;
    inline constexpr Event<GoOutputLine> GO_OUTPUT_LINE;
    inline constexpr Event<GoCommandExit> GO_COMMAND_EXIT;
    inline constexpr Event<GoCommandExit> GO_BUILD_FINISHED;
}
