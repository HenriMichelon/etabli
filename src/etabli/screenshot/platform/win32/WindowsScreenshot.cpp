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
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>

module etabli.screenshot.capture;

import std;
import etabli.locale;
import etabli.window_handles;

namespace etabli {
    namespace {
        struct Selection {
            POINT start{};
            POINT end{};
            RECT desktop{};
        };

        RECT normalize(
            POINT start,
            POINT end) {
            return {
                std::min(start.x, end.x),
                std::min(start.y, end.y),
                std::max(start.x, end.x),
                std::max(start.y, end.y)};
        }

        LRESULT CALLBACK selectionProc(
            HWND window,
            UINT message,
            WPARAM wParam,
            LPARAM lParam) {
            if (message == WM_NCCREATE) {
                const auto *creation = reinterpret_cast<const CREATESTRUCTW *>(lParam);
                SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
            }
            if (message == WM_PAINT) {
                const auto *selection = reinterpret_cast<const Selection *>(GetWindowLongPtrW(window, GWLP_USERDATA));
                PAINTSTRUCT paint{};
                const auto dc = BeginPaint(window, &paint);
                const auto bounds = normalize(selection->start, selection->end);
                FillRect(dc, &paint.rcPaint, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
                const RECT rectangle{
                    bounds.left - selection->desktop.left,
                    bounds.top - selection->desktop.top,
                    bounds.right - selection->desktop.left,
                    bounds.bottom - selection->desktop.top};
                FrameRect(dc, &rectangle, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
                EndPaint(window, &paint);
                return 0;
            }
            return DefWindowProcW(window, message, wParam, lParam);
        }

        std::optional<Selection> selectArea(
            const RECT &desktop,
            bool rectangle,
            std::stop_token stop) {
            const auto instance = GetModuleHandleW(nullptr);
            constexpr auto name = L"EtabliScreenshotSelection";
            WNDCLASSW type{};
            type.lpfnWndProc = selectionProc;
            type.hInstance = instance;
            type.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32515));
            type.lpszClassName = name;
            if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
                return {};
            }
            Selection selection{.desktop = desktop};
            const std::unique_ptr<std::remove_pointer_t<HWND>, decltype(&DestroyWindow)> overlay{
                CreateWindowExW(
                    WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
                    name,
                    L"",
                    WS_POPUP,
                    desktop.left,
                    desktop.top,
                    desktop.right - desktop.left,
                    desktop.bottom - desktop.top,
                    nullptr,
                    nullptr,
                    instance,
                    &selection),
                DestroyWindow};
            if (!overlay || !SetLayeredWindowAttributes(overlay.get(), 0, 100, LWA_ALPHA)) {
                return {};
            }
            ShowWindow(overlay.get(), SW_SHOW);
            SetForegroundWindow(overlay.get());
            bool dragging = false;
            while (!stop.stop_requested()) {
                MSG message{};
                while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                    if (message.message == WM_QUIT) {
                        return {};
                    }
                    DispatchMessageW(&message);
                }
                if ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) || (GetAsyncKeyState(VK_RBUTTON) & 0x8000)) {
                    return {};
                }
                const bool pressed = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
                if (pressed || dragging) {
                    if (!GetCursorPos(&selection.end)) {
                        return {};
                    }
                    if (!dragging) {
                        selection.start = selection.end;
                        dragging = true;
                    }
                    if (!pressed) {
                        return selection;
                    }
                    if (rectangle) {
                        InvalidateRect(overlay.get(), nullptr, FALSE);
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds{10});
            }
            return {};
        }
    }

    ScreenshotResult captureScreenshot(
        ScreenshotOptions options,
        WindowSystem,
        const std::optional<ScreenshotRegion> &,
        const std::filesystem::path &path,
        std::stop_token stop) {
        if (stop.stop_requested()) {
            return ScreenshotResult::CANCELLED;
        }
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        const auto x = GetSystemMetrics(SM_XVIRTUALSCREEN);
        const auto y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        const RECT desktop{x, y, x + GetSystemMetrics(SM_CXVIRTUALSCREEN), y + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
        RECT area = desktop;
        HWND target{};
        if (options.mode != ScreenshotMode::SCREEN) {
            const auto selection = selectArea(desktop, options.mode == ScreenshotMode::RECTANGLE, stop);
            if (!selection) {
                return ScreenshotResult::CANCELLED;
            }
            if (options.mode == ScreenshotMode::RECTANGLE) {
                area = normalize(selection->start, selection->end);
            } else {
                target = GetAncestor(WindowFromPoint(selection->end), GA_ROOT);
                if (!target || target == GetDesktopWindow() || target == GetShellWindow()) {
                    return ScreenshotResult::CANCELLED;
                }
            }
        }
        if (!waitForScreenshot(std::chrono::seconds{options.delay}, stop)) {
            return ScreenshotResult::CANCELLED;
        }
        DwmFlush();
        if (target && (IsIconic(target) ||
                       (FAILED(DwmGetWindowAttribute(target, DWMWA_EXTENDED_FRAME_BOUNDS, &area, sizeof(area))) &&
                        !GetWindowRect(target, &area)))) {
            return ScreenshotResult::FAILED;
        }
        RECT visible{};
        if (!IntersectRect(&visible, &area, &desktop)) {
            return ScreenshotResult::CANCELLED;
        }

        const int width = visible.right - visible.left;
        const int height = visible.bottom - visible.top;
        const auto screen = GetDC(nullptr);
        const std::unique_ptr<std::remove_pointer_t<HDC>, decltype(&DeleteDC)> memory{
            CreateCompatibleDC(screen),
            DeleteDC};
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void *pixels{};
        const std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)> bitmap{
            CreateDIBSection(screen, &info, DIB_RGB_COLORS, &pixels, nullptr, 0),
            DeleteObject};
        bool copied = false;
        if (screen && memory && bitmap) {
            const auto previous = SelectObject(memory.get(), bitmap.get());
            if (previous && previous != HGDI_ERROR) {
                copied = BitBlt(
                    memory.get(),
                    0,
                    0,
                    width,
                    height,
                    screen,
                    visible.left,
                    visible.top,
                    SRCCOPY | CAPTUREBLT);
                GdiFlush();
                SelectObject(memory.get(), previous);
            }
        }
        if (screen) {
            ReleaseDC(nullptr, screen);
        }
        if (!copied) {
            return ScreenshotResult::FAILED;
        }
        std::span data{static_cast<unsigned char *>(pixels), static_cast<std::size_t>(width) * height * 4};
        for (std::size_t i = 3; i < data.size(); i += 4) {
            data[i] = 255;
        }
        return writeScreenshotPng(path, width, height, data) ? ScreenshotResult::CAPTURED : ScreenshotResult::FAILED;
    }

    void openScreenshotFile(const std::filesystem::path &path) {
        const auto result = ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<std::intptr_t>(result) <= 32) {
            throw std::runtime_error{_T("etabli_launch_failed")};
        }
    }

    std::filesystem::path getScreenshotPicturesDirectory() {
        PWSTR path = nullptr;
        const auto result = SHGetKnownFolderPath(FOLDERID_Pictures, 0, nullptr, &path);
        const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> pictures{path, CoTaskMemFree};
        return SUCCEEDED(result) && pictures ? std::filesystem::path{pictures.get()} : std::filesystem::path{};
    }
}
