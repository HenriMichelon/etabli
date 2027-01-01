module;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

export module etabli.app.window_manager;

import std;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.platform.win32.window_events;

export namespace etabli {
    enum class WindowCommand { SNAP_LEFT, SNAP_RIGHT, MAXIMIZE, MINIMIZE, FULLSCREEN };

    inline constexpr Event<WindowCommand> MANAGE_FOREGROUND_WINDOW{};

    class WindowManager {
    public:
        WindowManager();
        ~WindowManager();

    private:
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

        std::unordered_map<HWND, ManagedWindow> windows;
        EventSubscriptions subscriptions;
        std::shared_ptr<void> watch;

        ManagedWindow *track(HWND window);
        void onWindowChanged(const NativeWindowNotification &notification);
        void manageForeground(WindowCommand command);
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
