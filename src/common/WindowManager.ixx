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

module;
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

export module etabli.window_manager;

import std;
#ifdef _WIN32
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.ui.core;
#endif

export namespace etabli {
    using WindowCycleNeighbor = void *(*)(void *context,
                                          void *window,
                                          bool reverse);
    using WindowCycleEligible = bool (*)(
        void *context,
        void *window);

    struct WindowCycleStep {
        void *target{};
        bool reminimizeSelection{};
    };

    WindowCycleStep nextWindowInCycle(
        void *context,
        void *boundary,
        void *selected,
        bool previewWasMinimized,
        bool reverse,
        WindowCycleNeighbor neighbor,
        WindowCycleEligible eligible);

    struct WindowMode {
        bool maximized;
        bool fullscreen;
    };

    enum class WindowModeToggle { MAXIMIZED, FULLSCREEN };

    struct WindowModeTransition {
        bool saveBounds;
        bool fitOutput;
        bool restoreBounds;
    };

    WindowMode toggleWindowMode(
        WindowMode current,
        WindowModeToggle toggle);
    WindowModeTransition transitionWindowMode(
        WindowMode current,
        WindowMode requested);

    struct WindowBounds {
        int x;
        int y;
        int width;
        int height;
    };

    struct WindowInsets {
        int left;
        int top;
        int right;
        int bottom;
    };

    WindowBounds fitWindowToWorkArea(
        WindowBounds window,
        WindowBounds workArea);
    std::optional<WindowBounds> insetWindowBounds(
        WindowBounds bounds,
        WindowInsets insets);
}

#ifdef _WIN32
namespace etabli {
    enum class NativeWindowChange { SHOWN, HIDDEN, DESTROYED, FOREGROUND, STATE, MOVING, MOVED };

    struct NativeWindowNotification {
        std::uintptr_t window;
        NativeWindowChange change;
        std::optional<Rect> bounds;
        std::optional<Point2D> pointer;
    };

}

export namespace etabli {
    inline constexpr Event<std::uintptr_t> ACTIVATE_EXTERNAL_WINDOW{};

    bool isApplicationWindow(std::uintptr_t window);
    void activateExternalWindow(std::uintptr_t window);

    enum class WindowCommand { SNAP_LEFT, SNAP_RIGHT, MAXIMIZE, MINIMIZE, FULLSCREEN };

    inline constexpr Event<WindowCommand> MANAGE_FOREGROUND_WINDOW{};
    enum class WindowCycleInput { NEXT, PREVIOUS, COMMIT };
    inline constexpr Event<WindowCycleInput> CYCLE_WINDOWS{};

    class WindowManager {
    public:
        WindowManager(
            NativeWindow &desktopWindow,
            const ui::Window &background);
        ~WindowManager();

        void updateDesktopWorkArea(
            int height,
            bool bottom);

    private:
        struct WorkAreaReservation {
            HMONITOR monitor;
            RECT monitorBounds;
            RECT previous;
            RECT applied;
        };

        struct FullscreenState {
            WINDOWPLACEMENT placement;
            LONG_PTR frame;
        };

        struct ManagedWindow {
            DWORD process;
            std::optional<Rect> dragStart;
            std::optional<RECT> floatingBounds;
            bool snappedLeft{};
            bool initialPlacementHandled{};
            std::optional<FullscreenState> fullscreen;
        };

        struct CycleWindow {
            HWND native{};
            std::weak_ptr<ui::Window> integrated;
        };

        std::unordered_map<HWND, ManagedWindow> windows;
        std::vector<CycleWindow> focusOrder;
        NativeWindow &desktopWindow;
        const ui::Window &background;
        HWND desktop;
        std::optional<WorkAreaReservation> reservation;
        std::chrono::steady_clock::time_point nextWorkAreaUpdate{};
        int lastBarHeight{};
        bool lastBarAtBottom{};
        std::vector<CycleWindow> cycleOrder;
        CycleWindow *cycleSelection{};
        bool cyclePreviewMinimized{};
        EventSubscriptions subscriptions;
        std::shared_ptr<void> watch;

        void restoreDesktopWorkArea() noexcept;
        ManagedWindow *track(HWND window);
        void onWindowChanged(const NativeWindowNotification &notification);
        void manageForeground(WindowCommand command);
        void cycleWindows(WindowCycleInput input);
        void promoteWindow(const CycleWindow &window);
        void enterFullscreen(
            HWND window,
            ManagedWindow &state);
        bool leaveFullscreen(
            HWND window,
            ManagedWindow &state);
        void snap(
            HWND window,
            ManagedWindow &state,
            bool left,
            HMONITOR display = nullptr);
    };
}

#endif
