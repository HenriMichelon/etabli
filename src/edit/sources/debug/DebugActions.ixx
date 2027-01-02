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
