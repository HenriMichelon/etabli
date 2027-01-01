export module etabli.platform.win32.window_events;

import std;
import etabli.event_manager;
import etabli.geometry_2d;

export namespace etabli {
    enum class NativeWindowChange { SHOWN, HIDDEN, DESTROYED, FOREGROUND, STATE, MOVING, MOVED };

    struct NativeWindowNotification {
        std::uintptr_t window;
        NativeWindowChange change;
        std::optional<Rect> bounds;
        std::optional<Point2D> pointer;
    };

    inline constexpr Event<NativeWindowNotification> NATIVE_WINDOW_CHANGED{};
    inline constexpr Event<std::uintptr_t> ACTIVATE_EXTERNAL_WINDOW{};

    std::shared_ptr<void> watchNativeWindows();
    bool isApplicationWindow(std::uintptr_t window);
    void activateExternalWindow(std::uintptr_t window);
}
