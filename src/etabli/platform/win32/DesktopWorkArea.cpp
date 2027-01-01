module;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

module etabli.app.desktop_work_area;

import std;
import etabli.log;
import etabli.window_handles;

namespace etabli {
    DesktopWorkArea::DesktopWorkArea(WindowHandles desktop) : desktop{static_cast<HWND>(desktop.window)} {}

    DesktopWorkArea::~DesktopWorkArea() { restore(); }

    void DesktopWorkArea::update(int height) {
        const auto now = std::chrono::steady_clock::now();
        if (height == lastHeight && now < nextUpdate) {
            return;
        }
        lastHeight = height;
        nextUpdate = now + std::chrono::milliseconds{250};
        const auto monitor = MonitorFromWindow(desktop, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (!monitor || !GetMonitorInfoW(monitor, &info)) {
            return;
        }
        if (reservation &&
            (reservation->monitor != monitor || !EqualRect(&reservation->monitorBounds, &info.rcMonitor))) {
            restore();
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
        target.top = std::clamp(info.rcMonitor.top + height, previous.top, previous.bottom - 1);
        if (!EqualRect(&target, &info.rcWork) && !SystemParametersInfoW(SPI_SETWORKAREA, 0, &target, SPIF_SENDCHANGE)) {
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "SPI_SETWORKAREA");
        }
        if (EqualRect(&target, &previous)) {
            reservation.reset();
        } else {
            reservation = Reservation{monitor, info.rcMonitor, previous, target};
        }
    }

    void DesktopWorkArea::restore() noexcept {
        if (!reservation) {
            return;
        }
        auto saved = *std::exchange(reservation, std::nullopt);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (!GetMonitorInfoW(saved.monitor, &info) || !EqualRect(&saved.applied, &info.rcWork)) {
            return;
        }
        RECT previous{
            info.rcMonitor.left + (saved.previous.left - saved.monitorBounds.left),
            info.rcMonitor.top + (saved.previous.top - saved.monitorBounds.top),
            info.rcMonitor.right - (saved.monitorBounds.right - saved.previous.right),
            info.rcMonitor.bottom - (saved.monitorBounds.bottom - saved.previous.bottom)};
        if (previous.left >= previous.right || previous.top >= previous.bottom) {
            previous = info.rcMonitor;
        }
        if (!SystemParametersInfoW(SPI_SETWORKAREA, 0, &previous, SPIF_SENDCHANGE)) {
            Log::warning("Could not restore the Windows work area: ", GetLastError());
        }
    }
}
