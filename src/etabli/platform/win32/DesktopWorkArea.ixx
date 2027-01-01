module;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

export module etabli.app.desktop_work_area;

import std;
import etabli.window_handles;

export namespace etabli {
    class DesktopWorkArea {
    public:
        DesktopWorkArea(WindowHandles desktop);
        ~DesktopWorkArea();

        DesktopWorkArea(const DesktopWorkArea &) = delete;
        DesktopWorkArea &operator=(const DesktopWorkArea &) = delete;

        void update(int height);

    private:
        struct Reservation {
            HMONITOR monitor;
            RECT monitorBounds;
            RECT previous;
            RECT applied;
        };

        HWND desktop;
        std::optional<Reservation> reservation;
        std::chrono::steady_clock::time_point nextUpdate{};
        int lastHeight{};

        void restore() noexcept;
    };
}
