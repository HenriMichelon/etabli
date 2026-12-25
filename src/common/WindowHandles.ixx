export module etabli.window_handles;

import std;

export namespace etabli {
    enum class WindowSystem { automatic, x11, wayland, win32 };

    struct WindowHandles {
        WindowSystem system;
        void *connection = nullptr;
        void *window = nullptr;
        std::uint32_t x11Window = 0;
    };
}
