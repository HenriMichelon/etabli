export module etabli.edit.projects.cmake.actions;

import std;
import etabli.edit.launch_profile;
import etabli.edit.events;
import etabli.edit.sources.lsp_types;
import etabli.event_manager;

export namespace etabli::edit {
    struct CMakeToolbarState {
        std::list<std::string> targets;
        std::string target;
        std::vector<std::string> debuggers;
        std::string debugger;
        std::string buildType;
        bool idle{};
        bool canClean{};
        bool canRun{};
        bool canDebug{};
        bool canStop{};
        bool targetLocked{};
    };

    struct CMakeDebugTarget {
        std::filesystem::path executable;
        std::filesystem::path directory;
        std::string debugger;
        std::string debuggerExecutable;
        LaunchProfile profile;
    };

    struct CMakeOutputLine {
        LogMessage message;
        std::optional<SymbolLocation> location{};
    };

    inline constexpr Event<> CMAKE_CONFIGURE;
    inline constexpr Event<> CMAKE_BUILD;
    inline constexpr Event<> CMAKE_CLEAN;
    inline constexpr Event<> CMAKE_RUN;
    inline constexpr Event<> CMAKE_DEBUG;
    inline constexpr Event<> CMAKE_STOP;
    inline constexpr Event<> SHOW_CMAKE_OUTPUT;
    inline constexpr Event<> CMAKE_REQUEST_STATE;
    inline constexpr Event<std::string> CMAKE_SELECT_TARGET;
    inline constexpr Event<std::string> CMAKE_SELECT_DEBUGGER;
    inline constexpr Event<std::string> CMAKE_SELECT_BUILD_TYPE;
    inline constexpr Event<CMakeToolbarState> CMAKE_STATE_CHANGED;
    inline constexpr Event<CMakeDebugTarget> CMAKE_DEBUG_TARGET;
    inline constexpr Event<CMakeOutputLine> CMAKE_OUTPUT;
}
