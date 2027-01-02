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

module etabli.window_manager;

import std;

namespace etabli {
    WindowCycleStep nextWindowInCycle(
        void *context,
        void *boundary,
        void *selected,
        bool previewWasMinimized,
        bool reverse,
        WindowCycleNeighbor neighbor,
        WindowCycleEligible eligible) {
        const auto start = selected ? selected : boundary;
        auto current = start;
        do {
            current = neighbor(context, current, reverse);
            if (current == start) {
                return {};
            }
            if (current != boundary && eligible(context, current)) {
                return {current, previewWasMinimized && selected != nullptr};
            }
        } while (true);
    }

    WindowMode toggleWindowMode(
        WindowMode current,
        WindowModeToggle toggle) {
        if (toggle == WindowModeToggle::FULLSCREEN) {
            current.fullscreen = !current.fullscreen;
        } else {
            current.maximized = !current.maximized;
        }
        return current;
    }

    WindowModeTransition transitionWindowMode(
        WindowMode current,
        WindowMode requested) {
        const auto wasFitted = current.maximized || current.fullscreen;
        const auto fitOutput = requested.maximized || requested.fullscreen;
        return {!wasFitted && fitOutput, fitOutput, wasFitted && !fitOutput};
    }

    WindowBounds fitWindowToWorkArea(
        WindowBounds window,
        WindowBounds workArea) {
        const auto width = std::min(window.width, workArea.width);
        const auto height = std::min(window.height, workArea.height);
        return {
            std::clamp(window.x, workArea.x, workArea.x + workArea.width - width),
            std::clamp(window.y, workArea.y, workArea.y + workArea.height - height),
            width,
            height};
    }

    std::optional<WindowBounds> insetWindowBounds(
        WindowBounds bounds,
        WindowInsets insets) {
        bounds.x += insets.left;
        bounds.y += insets.top;
        bounds.width -= insets.left + insets.right;
        bounds.height -= insets.top + insets.bottom;
        if (bounds.width <= 0 || bounds.height <= 0) {
            return std::nullopt;
        }
        return bounds;
    }
}

#ifdef __linux__
extern "C" void *etabli_next_window_in_cycle(
    void *context,
    void *boundary,
    void *selected,
    bool previewWasMinimized,
    bool reverse,
    etabli::WindowCycleNeighbor neighbor,
    etabli::WindowCycleEligible eligible,
    bool *reminimizeSelection) {
    const auto step = etabli::nextWindowInCycle(
        context,
        boundary,
        selected,
        previewWasMinimized,
        reverse,
        neighbor,
        eligible);
    *reminimizeSelection = step.reminimizeSelection;
    return step.target;
}

extern "C" void etabli_window_mode_transition(
    bool maximized,
    bool fullscreen,
    bool requestMaximized,
    bool requestFullscreen,
    bool *saveBounds,
    bool *fitOutput,
    bool *restoreBounds) {
    const auto transition = etabli::transitionWindowMode(
        {maximized, fullscreen},
        {requestMaximized, requestFullscreen});
    *saveBounds = transition.saveBounds;
    *fitOutput = transition.fitOutput;
    *restoreBounds = transition.restoreBounds;
}

extern "C" void etabli_toggle_window_mode(
    bool *maximized,
    bool *fullscreen,
    bool toggleFullscreen) {
    const auto toggle = toggleFullscreen ? etabli::WindowModeToggle::FULLSCREEN : etabli::WindowModeToggle::MAXIMIZED;
    const auto mode = etabli::toggleWindowMode({*maximized, *fullscreen}, toggle);
    *maximized = mode.maximized;
    *fullscreen = mode.fullscreen;
}

extern "C" void etabli_inset_window_bounds(
    int *x,
    int *y,
    int *width,
    int *height,
    int left,
    int top,
    int right,
    int bottom) {
    if (const auto bounds = etabli::insetWindowBounds({*x, *y, *width, *height}, {left, top, right, bottom})) {
        *x = bounds->x;
        *y = bounds->y;
        *width = bounds->width;
        *height = bounds->height;
    }
}
#endif
