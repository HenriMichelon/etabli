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

export module etabli.app.applications.events;

import std;
import etabli.ui.floating_window;
import etabli.event_manager;
import etabli.types;

export namespace etabli {
    struct LaunchFailure {
        std::string label;
        std::string reason;
    };

    struct ApplicationFavoriteRequest {
        std::string id;
        bool favorite;
    };

    struct OpenCategoryRequest {
        std::string id;
        std::optional<unique_id> source;
        std::shared_ptr<ui::FloatingWindow> replaceSource{};
    };

    inline constexpr Event<ApplicationFavoriteRequest> SET_APPLICATION_FAVORITE{};
    inline constexpr Event<std::string> APPLICATION_FAVORITES_SAVE_FAILED{};
    inline constexpr Event<> APPLICATION_FAVORITES_SAVED{};
    inline constexpr Event<std::string> LAUNCH_TOOL{};
#ifdef _WIN32
    inline constexpr Event<std::string> LAUNCH_TOOL_ELEVATED{};
#endif
    inline constexpr Event<OpenCategoryRequest> OPEN_CATEGORY{};
    inline constexpr Event<LaunchFailure> TOOL_LAUNCH_FAILED{};
    inline constexpr Event<> TOOL_LAUNCHED{};
    inline constexpr Event<> CATEGORY_VIEW_CHANGED{};
}
