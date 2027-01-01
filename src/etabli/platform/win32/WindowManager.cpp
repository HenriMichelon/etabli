module;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

module etabli.app.window_manager;

import std;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.platform.win32.window_events;

namespace etabli {
    namespace {
        constexpr LONG_PTR frameMask = WS_CAPTION | WS_THICKFRAME;

        bool setFrame(
            HWND window,
            LONG_PTR frame) {
            const auto style = GetWindowLongPtrW(window, GWL_STYLE);
            SetLastError(ERROR_SUCCESS);
            return SetWindowLongPtrW(window, GWL_STYLE, (style & ~frameMask) | frame) != 0 ||
                   GetLastError() == ERROR_SUCCESS;
        }

        std::optional<MONITORINFO> monitorInfo(HMONITOR display) {
            MONITORINFO info{};
            info.cbSize = sizeof(info);
            if (!display || !GetMonitorInfoW(display, &info)) {
                return std::nullopt;
            }
            return info;
        }

        std::optional<RECT> bounds(HWND window) {
            RECT rect{};
            if (!GetWindowRect(window, &rect)) {
                return std::nullopt;
            }
            return rect;
        }

        bool place(
            HWND window,
            const RECT &rect,
            UINT flags = SWP_ASYNCWINDOWPOS) {
            return SetWindowPos(
                       window,
                       nullptr,
                       rect.left,
                       rect.top,
                       rect.right - rect.left,
                       rect.bottom - rect.top,
                       SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | flags) != FALSE;
        }

        RECT fitToWorkArea(
            const RECT &rect,
            const RECT &work) {
            const auto width = std::min(rect.right - rect.left, work.right - work.left);
            const auto height = std::min(rect.bottom - rect.top, work.bottom - work.top);
            const auto x = std::clamp(rect.left, work.left, work.right - width);
            const auto y = std::clamp(rect.top, work.top, work.bottom - height);
            return {x, y, x + width, y + height};
        }
    }

    WindowManager::WindowManager() {
        subscriptions.subscribe(NATIVE_WINDOW_CHANGED, [this](const auto &event) { onWindowChanged(event.payload); });
        subscriptions.subscribe(MANAGE_FOREGROUND_WINDOW, [this](const auto &event) {
            manageForeground(event.payload);
        });
        subscriptions.subscribe(ACTIVATE_EXTERNAL_WINDOW, [this](const auto &event) {
            if (isApplicationWindow(event.payload)) {
                activateExternalWindow(event.payload);
            }
        });
        watch = watchNativeWindows();
        struct InitialWindows {
            WindowManager &manager;
            std::exception_ptr error;
        } initial{*this};
        const auto collect = [](HWND window, LPARAM data) -> BOOL {
            auto &state = *reinterpret_cast<InitialWindows *>(data);
            try {
                if (auto *managed = state.manager.track(window)) {
                    managed->initialPlacementHandled = true;
                }
                return TRUE;
            } catch (...) {
                state.error = std::current_exception();
                return FALSE;
            }
        };
        if (!EnumWindows(collect, reinterpret_cast<LPARAM>(&initial))) {
            if (initial.error) {
                std::rethrow_exception(initial.error);
            }
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "EnumWindows");
        }
    }

    WindowManager::~WindowManager() {
        watch.reset();
        for (auto &[window, state] : windows) {
            DWORD process{};
            GetWindowThreadProcessId(window, &process);
            if (state.fullscreen && process == state.process) {
                leaveFullscreen(window, state);
            }
        }
    }

    WindowManager::ManagedWindow *WindowManager::track(HWND window) {
        const auto id = reinterpret_cast<std::uintptr_t>(window);
        DWORD process{};
        GetWindowThreadProcessId(window, &process);
        if (!process || process == GetCurrentProcessId() || !isApplicationWindow(id)) {
            return nullptr;
        }
        const auto known = windows.find(window);
        if (known != windows.end() && known->second.process == process) {
            return &known->second;
        }
        const auto style = GetWindowLongPtrW(window, GWL_STYLE);
        const auto extended = GetWindowLongPtrW(window, GWL_EXSTYLE);
        if (!(style & WS_CAPTION) && !(extended & WS_EX_APPWINDOW)) {
            return nullptr;
        }
        auto [entry, inserted] = windows.try_emplace(window, ManagedWindow{.process = process});
        if (!inserted && entry->second.process != process) {
            entry->second = ManagedWindow{.process = process};
        }
        return &entry->second;
    }

    void WindowManager::onWindowChanged(const NativeWindowNotification &notification) {
        const auto window = reinterpret_cast<HWND>(notification.window);
        if (notification.change == NativeWindowChange::DESTROYED) {
            windows.erase(window);
            return;
        }
        if (notification.change == NativeWindowChange::HIDDEN && !IsWindowVisible(window)) {
            const auto entry = windows.find(window);
            if (entry != windows.end() && !entry->second.fullscreen) {
                windows.erase(entry);
            }
            return;
        }
        auto *state = track(window);
        if (!state || state->fullscreen) {
            return;
        }
        switch (notification.change) {
        case NativeWindowChange::SHOWN:
            if (!std::exchange(state->initialPlacementHandled, true) && !IsIconic(window) && !IsZoomed(window)) {
                const auto rect = bounds(window);
                const auto monitor = monitorInfo(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
                if (rect && monitor && !EqualRect(&*rect, &monitor->rcMonitor)) {
                    auto fitted = fitToWorkArea(*rect, monitor->rcWork);
                    if (!(GetWindowLongPtrW(window, GWL_STYLE) & WS_THICKFRAME)) {
                        fitted.right = fitted.left + rect->right - rect->left;
                        fitted.bottom = fitted.top + rect->bottom - rect->top;
                    }
                    if (!EqualRect(&*rect, &fitted)) {
                        place(window, fitted);
                    }
                }
            }
            break;
        case NativeWindowChange::MOVING:
            state->dragStart = notification.bounds;
            break;
        case NativeWindowChange::MOVED: {
            const auto start = std::exchange(state->dragStart, std::nullopt);
            const auto &rect = notification.bounds;
            if (!start || !rect || *start == *rect || IsZoomed(window)) {
                break;
            }
            state->floatingBounds.reset();
            if (start->width != rect->width || start->height != rect->height || !notification.pointer) {
                break;
            }
            const POINT pointer{static_cast<LONG>(notification.pointer->x), static_cast<LONG>(notification.pointer->y)};
            const auto display = MonitorFromPoint(pointer, MONITOR_DEFAULTTONULL);
            const auto monitor = monitorInfo(display);
            if (!monitor) {
                break;
            }
            const auto &work = monitor->rcWork;
            const auto margin = std::max(1, MulDiv(8, static_cast<int>(GetDpiForWindow(window)), 96));
            if (pointer.y >= work.top && pointer.y < work.bottom &&
                (pointer.x <= work.left + margin || pointer.x >= work.right - margin - 1)) {
                snap(window, *state, pointer.x <= work.left + margin, display);
            }
            break;
        }
        default:
            break;
        }
    }

    void WindowManager::manageForeground(WindowCommand command) {
        const auto window = GetForegroundWindow();
        auto *state = track(window);
        if (!state) {
            return;
        }
        if (command == WindowCommand::FULLSCREEN) {
            if (state->fullscreen) {
                leaveFullscreen(window, *state);
            } else {
                enterFullscreen(window, *state);
            }
            return;
        }
        if (command != WindowCommand::MINIMIZE && state->fullscreen && !leaveFullscreen(window, *state)) {
            return;
        }
        const auto style = GetWindowLongPtrW(window, GWL_STYLE);
        switch (command) {
        case WindowCommand::SNAP_LEFT:
        case WindowCommand::SNAP_RIGHT:
            snap(window, *state, command == WindowCommand::SNAP_LEFT);
            break;
        case WindowCommand::MAXIMIZE:
            if (style & WS_MAXIMIZEBOX) {
                ShowWindowAsync(window, IsZoomed(window) ? SW_RESTORE : SW_MAXIMIZE);
            }
            break;
        case WindowCommand::MINIMIZE:
            if (style & WS_MINIMIZEBOX) {
                ShowWindowAsync(window, SW_MINIMIZE);
            }
            break;
        case WindowCommand::FULLSCREEN:
            break;
        }
    }

    void WindowManager::enterFullscreen(
        HWND window,
        ManagedWindow &state) {
        const auto frame = GetWindowLongPtrW(window, GWL_STYLE) & frameMask;
        const auto monitor = monitorInfo(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
        WINDOWPLACEMENT placement{};
        placement.length = sizeof(placement);
        if (!frame || !monitor || !GetWindowPlacement(window, &placement)) {
            return;
        }
        if (IsZoomed(window)) {
            auto normal = placement;
            normal.showCmd = SW_SHOWNOACTIVATE;
            if (!SetWindowPlacement(window, &normal)) {
                return;
            }
        }
        state.fullscreen = FullscreenState{placement, frame};
        if (!setFrame(window, 0) || !place(window, monitor->rcMonitor, SWP_FRAMECHANGED)) {
            leaveFullscreen(window, state);
        }
    }

    bool WindowManager::leaveFullscreen(
        HWND window,
        ManagedWindow &state) {
        const auto &saved = *state.fullscreen;
        auto placement = saved.placement;
        if (!IsWindowVisible(window)) {
            placement.showCmd = SW_HIDE;
        } else if (IsIconic(window)) {
            placement.showCmd = SW_SHOWMINNOACTIVE;
        } else if (placement.showCmd == SW_SHOWNORMAL) {
            placement.showCmd = SW_SHOWNOACTIVATE;
        }
        if (!setFrame(window, saved.frame) ||
            !SetWindowPos(
                window,
                nullptr,
                0,
                0,
                0,
                0,
                SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER) ||
            !SetWindowPlacement(window, &placement)) {
            return false;
        }
        state.fullscreen.reset();
        return true;
    }

    void WindowManager::snap(
        HWND window,
        ManagedWindow &state,
        bool left,
        HMONITOR display) {
        if (!(GetWindowLongPtrW(window, GWL_STYLE) & WS_THICKFRAME) || IsIconic(window)) {
            return;
        }
        const auto current = bounds(window);
        const auto monitor = monitorInfo(display ? display : MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
        if (!current || !monitor) {
            return;
        }
        if (IsZoomed(window)) {
            WINDOWPLACEMENT placement{};
            placement.length = sizeof(placement);
            if (!GetWindowPlacement(window, &placement)) {
                return;
            }
            auto normal = placement.rcNormalPosition;
            OffsetRect(
                &normal,
                monitor->rcWork.left - monitor->rcMonitor.left,
                monitor->rcWork.top - monitor->rcMonitor.top);
            state.floatingBounds = normal;
            if (!ShowWindowAsync(window, SW_RESTORE)) {
                state.floatingBounds.reset();
                return;
            }
        } else if (!display && state.floatingBounds && state.snappedLeft == left) {
            if (place(window, fitToWorkArea(*state.floatingBounds, monitor->rcWork))) {
                state.floatingBounds.reset();
            }
            return;
        }
        auto target = monitor->rcWork;
        const auto middle = target.left + (target.right - target.left) / 2;
        if (left) {
            target.right = middle;
        } else {
            target.left = middle;
        }
        if (place(window, target)) {
            if (!state.floatingBounds) {
                state.floatingBounds = *current;
            }
            state.snappedLeft = left;
        }
    }
}
