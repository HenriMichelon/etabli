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
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <dwmapi.h>
#include <windows.h>

module etabli.window_manager;

import std;
import etabli.context;
import etabli.log;
import etabli.event_subscriptions;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.ui.menu;
import etabli.window_handles;

namespace etabli {
    namespace {
        constexpr Event<NativeWindowNotification> NATIVE_WINDOW_CHANGED{};

        struct MouseDrag {
            HWND window{};
            DWORD thread{};
            DWORD process{};
            UINT releaseMessage{};
            POINT origin{};
            RECT initial{};
            bool leftEdge{};
            bool topEdge{};
        };

        MouseDrag mouseDrag;

        LRESULT CALLBACK handleMouse(
            int code,
            WPARAM message,
            LPARAM data);

        void CALLBACK notify(
            HWINEVENTHOOK,
            DWORD event,
            HWND window,
            LONG object,
            LONG child,
            DWORD,
            DWORD) {
            if (!window || object != OBJID_WINDOW || child != CHILDID_SELF) {
                return;
            }
            NativeWindowChange change;
            switch (event) {
            case EVENT_OBJECT_SHOW:
                change = NativeWindowChange::SHOWN;
                break;
            case EVENT_OBJECT_HIDE:
                change = NativeWindowChange::HIDDEN;
                break;
            case EVENT_OBJECT_DESTROY:
                change = NativeWindowChange::DESTROYED;
                break;
            case EVENT_SYSTEM_FOREGROUND:
                change = NativeWindowChange::FOREGROUND;
                break;
            case EVENT_SYSTEM_MINIMIZESTART:
            case EVENT_SYSTEM_MINIMIZEEND:
                change = NativeWindowChange::STATE;
                break;
            case EVENT_SYSTEM_MOVESIZESTART:
                change = NativeWindowChange::MOVING;
                break;
            case EVENT_SYSTEM_MOVESIZEEND:
                change = NativeWindowChange::MOVED;
                break;
            default:
                return;
            }
            if (change != NativeWindowChange::HIDDEN && change != NativeWindowChange::DESTROYED &&
                GetAncestor(window, GA_ROOT) != window) {
                return;
            }
            try {
                NativeWindowNotification notification{reinterpret_cast<std::uintptr_t>(window), change};
                if (change == NativeWindowChange::MOVING || change == NativeWindowChange::MOVED) {
                    RECT rect{};
                    if (GetWindowRect(window, &rect)) {
                        notification.bounds = Rect{
                            static_cast<float>(rect.left),
                            static_cast<float>(rect.top),
                            static_cast<float>(rect.right - rect.left),
                            static_cast<float>(rect.bottom - rect.top)};
                    }
                }
                if (change == NativeWindowChange::MOVED) {
                    POINT pointer{};
                    if (GetCursorPos(&pointer)) {
                        notification.pointer = Point2D{static_cast<float>(pointer.x), static_cast<float>(pointer.y)};
                    }
                }
                ctx().events.push(NATIVE_WINDOW_CHANGED, notification);
            } catch (...) {
            }
        }
    }

    static std::shared_ptr<void> watchNativeWindows() {
        using Hook = std::shared_ptr<void>;
        auto hooks = std::make_shared<std::vector<Hook>>();
        constexpr std::pair<DWORD, DWORD> ranges[]{
            {EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND},
            {EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MOVESIZEEND},
            {EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND},
            {EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE},
        };
        for (const auto &[first, last] : ranges) {
            const auto hook = SetWinEventHook(
                first,
                last,
                nullptr,
                notify,
                0,
                0,
                WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
            if (!hook) {
                throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "SetWinEventHook");
            }
            Hook registration{hook, [](void *handle) { UnhookWinEvent(static_cast<HWINEVENTHOOK>(handle)); }};
            hooks->push_back(std::move(registration));
        }
        const auto mouseHook = SetWindowsHookExW(WH_MOUSE_LL, handleMouse, GetModuleHandleW(nullptr), 0);
        if (!mouseHook) {
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "SetWindowsHookExW");
        }
        Hook mouseRegistration{mouseHook, [](void *handle) {
                                   UnhookWindowsHookEx(static_cast<HHOOK>(handle));
                                   mouseDrag = {};
                               }};
        hooks->push_back(std::move(mouseRegistration));
        return hooks;
    }

    bool isApplicationWindow(std::uintptr_t id) {
        const auto window = reinterpret_cast<HWND>(id);
        if (!window || window == GetShellWindow() || window == GetDesktopWindow() || !IsWindowVisible(window) ||
            GetAncestor(window, GA_ROOT) != window) {
            return false;
        }
        const auto style = GetWindowLongPtrW(window, GWL_EXSTYLE);
        if (!(style & WS_EX_APPWINDOW) && ((style & WS_EX_TOOLWINDOW) || GetWindow(window, GW_OWNER))) {
            return false;
        }
        DWORD cloaked{};
        return FAILED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) || !cloaked;
    }

    void activateExternalWindow(std::uintptr_t id) {
        const auto window = reinterpret_cast<HWND>(id);
        if (IsIconic(window)) {
            ShowWindowAsync(window, SW_RESTORE);
        }
        const auto popup = GetLastActivePopup(window);
        SetForegroundWindow(popup && IsWindowVisible(popup) ? popup : window);
    }
}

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

        bool beginMouseDrag(
            UINT message,
            POINT pointer) {
            const auto window = GetAncestor(WindowFromPoint(pointer), GA_ROOT);
            DWORD process{};
            const auto thread = GetWindowThreadProcessId(window, &process);
            if (!thread || process == GetCurrentProcessId() ||
                !isApplicationWindow(reinterpret_cast<std::uintptr_t>(window)) || IsZoomed(window)) {
                return false;
            }

            const bool resizing = message == WM_RBUTTONDOWN;
            const auto style = GetWindowLongPtrW(window, GWL_STYLE);
            const auto rect = bounds(window);
            if (!rect || (resizing && !(style & WS_THICKFRAME))) {
                return false;
            }

            mouseDrag = {
                window,
                thread,
                process,
                resizing ? UINT{WM_RBUTTONUP} : UINT{WM_LBUTTONUP},
                pointer,
                *rect,
                pointer.x < rect->left + (rect->right - rect->left) / 2,
                pointer.y < rect->top + (rect->bottom - rect->top) / 2};
            return true;
        }

        void updateMouseDrag(POINT pointer) {
            DWORD process{};
            const auto thread = GetWindowThreadProcessId(mouseDrag.window, &process);
            if (thread != mouseDrag.thread || process != mouseDrag.process || IsIconic(mouseDrag.window) ||
                IsZoomed(mouseDrag.window)) {
                mouseDrag.window = nullptr;
                return;
            }

            const auto dx = pointer.x - mouseDrag.origin.x;
            const auto dy = pointer.y - mouseDrag.origin.y;
            auto rect = mouseDrag.initial;
            if (mouseDrag.releaseMessage == WM_LBUTTONUP) {
                OffsetRect(&rect, dx, dy);
                place(mouseDrag.window, rect, SWP_ASYNCWINDOWPOS | SWP_NOSIZE);
                return;
            }

            const auto minWidth = std::min(rect.right - rect.left, static_cast<LONG>(GetSystemMetrics(SM_CXMINTRACK)));
            const auto minHeight = std::min(rect.bottom - rect.top, static_cast<LONG>(GetSystemMetrics(SM_CYMINTRACK)));
            if (mouseDrag.leftEdge) {
                rect.left = std::min(rect.left + dx, rect.right - minWidth);
            } else {
                rect.right = std::max(rect.right + dx, rect.left + minWidth);
            }
            if (mouseDrag.topEdge) {
                rect.top = std::min(rect.top + dy, rect.bottom - minHeight);
            } else {
                rect.bottom = std::max(rect.bottom + dy, rect.top + minHeight);
            }
            place(mouseDrag.window, rect);
        }

        LRESULT CALLBACK handleMouse(
            int code,
            WPARAM message,
            LPARAM data) {
            if (code != HC_ACTION) {
                return CallNextHookEx(nullptr, code, message, data);
            }

            const auto &event = *reinterpret_cast<const MSLLHOOKSTRUCT *>(data);
            if (mouseDrag.releaseMessage) {
                if (message == mouseDrag.releaseMessage) {
                    if (mouseDrag.window) {
                        updateMouseDrag(event.pt);
                    }
                    mouseDrag = {};
                    return 1;
                }
                if (message == WM_MOUSEMOVE && mouseDrag.window) {
                    updateMouseDrag(event.pt);
                }
            } else if (
                (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN) && (GetAsyncKeyState(VK_MENU) & 0x8000) &&
                beginMouseDrag(static_cast<UINT>(message), event.pt)) {
                return 1;
            }
            return CallNextHookEx(nullptr, code, message, data);
        }

        WindowBounds toBounds(const RECT &rect) {
            return {
                static_cast<int>(rect.left),
                static_cast<int>(rect.top),
                static_cast<int>(rect.right - rect.left),
                static_cast<int>(rect.bottom - rect.top)};
        }

        RECT toRect(WindowBounds bounds) {
            return {bounds.x, bounds.y, bounds.x + bounds.width, bounds.y + bounds.height};
        }
    }

    WindowManager::WindowManager(
        NativeWindow &desktopWindow,
        const ui::Window &background)
        : desktopWindow{desktopWindow},
          background{background},
          desktop{static_cast<HWND>(desktopWindow.handles().window)} {
        subscriptions.subscribe(NATIVE_WINDOW_CHANGED, [this](const auto &event) { onWindowChanged(event.payload); });
        subscriptions.subscribe(MANAGE_FOREGROUND_WINDOW, [this](const auto &event) {
            manageForeground(event.payload);
        });
        subscriptions.subscribe(CYCLE_WINDOWS, [this](const auto &event) { cycleWindows(event.payload); });
        subscriptions.subscribe(UI_WINDOW_FOCUSED, [this](const auto &event) {
            if (cycleSelection || GetAncestor(GetForegroundWindow(), GA_ROOTOWNER) != desktop) {
                return;
            }
            const auto focused = event.payload.lock();
            if (focused && focused.get() != &this->background && focused == this->desktopWindow.getUiFocusedWindow() &&
                !std::dynamic_pointer_cast<ui::PopupMenu>(focused)) {
                promoteWindow({.integrated = focused});
            }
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
        restoreDesktopWorkArea();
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
        if (inserted) {
            focusOrder.push_back({.native = window});
        }
        if (!inserted && entry->second.process != process) {
            entry->second = ManagedWindow{.process = process};
        }
        return &entry->second;
    }

    void WindowManager::onWindowChanged(const NativeWindowNotification &notification) {
        const auto window = reinterpret_cast<HWND>(notification.window);
        if (notification.change == NativeWindowChange::DESTROYED) {
            windows.erase(window);
            std::erase_if(focusOrder, [window](const auto &candidate) { return candidate.native == window; });
            for (auto &candidate : cycleOrder) {
                if (candidate.native == window) {
                    candidate.native = nullptr;
                }
            }
            return;
        }
        if (notification.change == NativeWindowChange::HIDDEN && !IsWindowVisible(window)) {
            const auto entry = windows.find(window);
            if (entry != windows.end() && !entry->second.fullscreen) {
                windows.erase(entry);
                std::erase_if(focusOrder, [window](const auto &candidate) { return candidate.native == window; });
            }
            return;
        }
        auto *state = track(window);
        if (state && notification.change == NativeWindowChange::FOREGROUND && !cycleSelection &&
            GetAncestor(GetForegroundWindow(), GA_ROOTOWNER) == window) {
            promoteWindow({.native = window});
        }
        if (!state || state->fullscreen) {
            return;
        }
        switch (notification.change) {
        case NativeWindowChange::SHOWN:
            if (!std::exchange(state->initialPlacementHandled, true) && !IsIconic(window) && !IsZoomed(window)) {
                const auto rect = bounds(window);
                const auto monitor = monitorInfo(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
                if (rect && monitor && !EqualRect(&*rect, &monitor->rcMonitor)) {
                    auto fitted = toRect(fitWindowToWorkArea(toBounds(*rect), toBounds(monitor->rcWork)));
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

    void WindowManager::promoteWindow(const CycleWindow &window) {
        const auto integrated = window.integrated.lock();
        if (!window.native && !integrated) {
            return;
        }
        const auto entry = std::ranges::find_if(focusOrder, [&](const auto &candidate) {
            return window.native ? candidate.native == window.native : candidate.integrated.lock() == integrated;
        });
        if (entry == focusOrder.end()) {
            focusOrder.insert(focusOrder.begin(), window);
        } else {
            std::rotate(focusOrder.begin(), entry, entry + 1);
        }
    }

    void WindowManager::cycleWindows(WindowCycleInput input) {
        if (input == WindowCycleInput::COMMIT) {
            if (cycleSelection) {
                promoteWindow(*cycleSelection);
            }
            cycleSelection = nullptr;
            cyclePreviewMinimized = false;
            cycleOrder.clear();
            return;
        }

        auto integrated = desktopWindow.getUiCycleWindows(background);
        std::erase_if(integrated, [](const auto &window) {
            return std::dynamic_pointer_cast<ui::PopupMenu>(window) != nullptr;
        });
        auto *current = cycleSelection;
        if (cycleOrder.empty()) {
            const auto foreground = GetAncestor(GetForegroundWindow(), GA_ROOTOWNER);
            std::erase_if(focusOrder, [](const auto &candidate) {
                return !candidate.native && candidate.integrated.expired();
            });
            for (const auto &window : integrated) {
                const auto known = std::ranges::any_of(focusOrder, [&](const auto &candidate) {
                    return candidate.integrated.lock() == window;
                });
                if (!known) {
                    focusOrder.push_back({.integrated = window});
                }
            }
            const auto focused = foreground == desktop ? desktopWindow.getUiFocusedWindow() : nullptr;
            if (track(foreground)) {
                promoteWindow({.native = foreground});
            } else if (focused && std::ranges::find(integrated, focused) != integrated.end()) {
                promoteWindow({.integrated = focused});
            }
            cycleOrder = focusOrder;
            const auto entry = std::ranges::find_if(cycleOrder, [&](const auto &candidate) {
                return candidate.native ? candidate.native == foreground
                                        : focused && candidate.integrated.lock() == focused;
            });
            if (entry != cycleOrder.end()) {
                current = &*entry;
            }
        }
        if (cycleOrder.empty()) {
            return;
        }

        struct Cycle {
            std::vector<CycleWindow> &order;
            const std::vector<std::shared_ptr<ui::Window>> &integrated;
        } cycle{cycleOrder, integrated};
        const auto neighbor = [](void *context, void *candidate, bool reverse) -> void * {
            auto &order = static_cast<Cycle *>(context)->order;
            auto *window = static_cast<CycleWindow *>(candidate);
            if (!window) {
                return reverse ? &order.back() : &order.front();
            }
            if (reverse) {
                return window == &order.front() ? nullptr : window - 1;
            }
            return window == &order.back() ? nullptr : window + 1;
        };
        const auto eligible = [](void *context, void *candidate) {
            const auto &window = *static_cast<CycleWindow *>(candidate);
            if (window.native) {
                return isApplicationWindow(reinterpret_cast<std::uintptr_t>(window.native));
            }
            const auto &integrated = static_cast<Cycle *>(context)->integrated;
            const auto content = window.integrated.lock();
            return content && std::ranges::find(integrated, content) != integrated.end();
        };
        const auto step = nextWindowInCycle(
            &cycle,
            nullptr,
            current,
            cyclePreviewMinimized,
            input == WindowCycleInput::PREVIOUS,
            neighbor,
            eligible);
        const auto next = static_cast<CycleWindow *>(step.target);
        if (!next) {
            if (!cycleSelection) {
                cycleOrder.clear();
            }
            return;
        }
        if (step.reminimizeSelection && cycleSelection && cycleSelection->native && IsWindow(cycleSelection->native)) {
            ShowWindowAsync(cycleSelection->native, SW_SHOWMINNOACTIVE);
        }
        cycleSelection = next;
        cyclePreviewMinimized = next->native && IsIconic(next->native);
        if (next->native) {
            SetWindowPos(desktop, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            activateExternalWindow(reinterpret_cast<std::uintptr_t>(next->native));
        } else if (const auto content = next->integrated.lock()) {
            desktopWindow.activateUiWindow(content);
            SetForegroundWindow(desktop);
        }
    }

    void WindowManager::manageForeground(WindowCommand command) {
        const auto window = GetForegroundWindow();
        auto *state = track(window);
        if (!state) {
            return;
        }
        if (command == WindowCommand::FULLSCREEN) {
            const auto next = toggleWindowMode(
                {IsZoomed(window) != FALSE, state->fullscreen.has_value()},
                WindowModeToggle::FULLSCREEN);
            if (next.fullscreen) {
                enterFullscreen(window, *state);
            } else {
                leaveFullscreen(window, *state);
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
                const auto next = toggleWindowMode({IsZoomed(window) != FALSE, false}, WindowModeToggle::MAXIMIZED);
                ShowWindowAsync(window, next.maximized ? SW_MAXIMIZE : SW_RESTORE);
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
            if (place(
                    window,
                    toRect(fitWindowToWorkArea(toBounds(*state.floatingBounds), toBounds(monitor->rcWork))))) {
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

    void WindowManager::updateDesktopWorkArea(
        int height,
        bool bottom) {
        const auto now = std::chrono::steady_clock::now();
        if (height == lastBarHeight && bottom == lastBarAtBottom && now < nextWorkAreaUpdate) {
            return;
        }
        lastBarHeight = height;
        lastBarAtBottom = bottom;
        nextWorkAreaUpdate = now + std::chrono::milliseconds{250};
        const auto monitor = MonitorFromWindow(desktop, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (!monitor || !GetMonitorInfoW(monitor, &info)) {
            return;
        }
        if (reservation &&
            (reservation->monitor != monitor || !EqualRect(&reservation->monitorBounds, &info.rcMonitor))) {
            restoreDesktopWorkArea();
            if (!GetMonitorInfoW(monitor, &info)) {
                return;
            }
        }
        const auto previous = reservation && EqualRect(&reservation->applied, &info.rcWork) ? reservation->previous
                                                                                            : info.rcWork;
        if (previous.top >= previous.bottom) {
            return;
        }
        auto target = previous;
        if (bottom) {
            target.bottom = std::clamp(info.rcMonitor.bottom - height, previous.top + 1, previous.bottom);
        } else {
            target.top = std::clamp(info.rcMonitor.top + height, previous.top, previous.bottom - 1);
        }
        if (!EqualRect(&target, &info.rcWork) && !SystemParametersInfoW(SPI_SETWORKAREA, 0, &target, SPIF_SENDCHANGE)) {
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "SPI_SETWORKAREA");
        }
        if (EqualRect(&target, &previous)) {
            reservation.reset();
        } else {
            reservation = WorkAreaReservation{monitor, info.rcMonitor, previous, target};
        }
    }

    void WindowManager::restoreDesktopWorkArea() noexcept {
        if (!reservation) {
            return;
        }
        auto saved = *std::exchange(reservation, std::nullopt);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (!GetMonitorInfoW(saved.monitor, &info) || !EqualRect(&saved.applied, &info.rcWork)) {
            return;
        }
        const auto monitor = toBounds(info.rcMonitor);
        const auto previousBounds = insetWindowBounds(
            monitor,
            {static_cast<int>(saved.previous.left - saved.monitorBounds.left),
             static_cast<int>(saved.previous.top - saved.monitorBounds.top),
             static_cast<int>(saved.monitorBounds.right - saved.previous.right),
             static_cast<int>(saved.monitorBounds.bottom - saved.previous.bottom)});
        auto previous = toRect(previousBounds.value_or(monitor));
        if (!SystemParametersInfoW(SPI_SETWORKAREA, 0, &previous, SPIF_SENDCHANGE)) {
            Log::warning("Could not restore the Windows work area: ", GetLastError());
        }
    }
}
