export module etabli.edit.sources.debug_actions;

import std;
import etabli.event_manager;
import etabli.signal_manager;
import etabli.types;

export namespace etabli::edit {
    struct DebugBreakpoint {
        std::filesystem::path file;
        std::size_t line;
    };

    using ProjectBreakpoints = std::map<std::filesystem::path, std::set<std::size_t>>;

    struct DebugSourceMarkers {
        bool enabled{};
        std::set<std::size_t> breakpoints;
        std::optional<std::size_t> executionLine;
    };

    struct DebugSourceQuery {
        unique_id windowId;
        const std::filesystem::path &file;
        DebugSourceMarkers &markers;
    };

    inline constexpr Event<DebugBreakpoint> TOGGLE_DEBUG_BREAKPOINT;
    inline constexpr Event<> DEBUG_SOURCE_CHANGED;
    inline constexpr Signal<DebugSourceQuery> QUERY_DEBUG_SOURCE;
}
