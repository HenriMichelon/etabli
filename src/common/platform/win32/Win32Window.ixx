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
#include <ole2.h>
#include <windows.h>
#include <windowsx.h>

export module etabli.platform.win32;

import std;
import etabli.web_link;
import etabli.platform.win32.link_drop_target;
import etabli.resources.cursor_images;
import etabli.window_backend;
import etabli.window_event;
import etabli.window_handles;

export namespace etabli {
    class Win32Window final : public WindowBackend {
    public:
        Win32Window(
            const std::string &title,
            int width,
            int height,
            bool maximized = false,
            WindowSize iconSize = {},
            std::span<const std::uint32_t> iconPixels = {},
            bool fullscreen = false,
            bool desktop = false,
            bool handleAltF4AsKey = false)
            : width(width),
              height(height),
              desktop(desktop),
              handleAltF4AsKey(handleAltF4AsKey) {
            const auto titleWide = wideTitle(title);
            const auto borderless = fullscreen || desktop;
            const DWORD style = borderless ? WS_POPUP : WS_OVERLAPPEDWINDOW;
            RECT bounds{0, 0, width, height};
            if (borderless) {
                bounds = primaryMonitorBounds();
            } else if (!AdjustWindowRectEx(&bounds, style, FALSE, 0)) {
                throw std::runtime_error("Cannot calculate Win32 window bounds");
            }
            window = CreateWindowExW(
                desktop ? WS_EX_APPWINDOW : 0,
                MAKEINTRESOURCEW(windowClass()),
                titleWide.c_str(),
                style,
                borderless ? bounds.left : CW_USEDEFAULT,
                borderless ? bounds.top : CW_USEDEFAULT,
                bounds.right - bounds.left,
                bounds.bottom - bounds.top,
                nullptr,
                nullptr,
                GetModuleHandleW(nullptr),
                this);
            if (!window) {
                throw std::runtime_error("Cannot create Win32 window");
            }
            if (!iconPixels.empty()) {
                icon = createIcon(iconSize, iconPixels);
                if (icon) {
                    SendMessageW(window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
                    SendMessageW(window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
                }
            }
            if (desktop) {
                SetWindowPos(
                    window,
                    HWND_BOTTOM,
                    0,
                    0,
                    0,
                    0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            } else {
                ShowWindow(window, maximized && !fullscreen ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
            }
        }

        ~Win32Window() override {
            if (webLinkDropRegistered) {
                RevokeDragDrop(window);
                OleUninitialize();
            }
            if (window) {
                DestroyWindow(window);
            }
            if (icon) {
                DestroyIcon(icon);
            }
            for (const auto &entry : cursors) {
                if (entry.second) {
                    if (GetCursor() == entry.second) {
                        SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
                    }
                    DestroyCursor(entry.second);
                }
            }
        }

        std::optional<NativeWindowEvent> nextEvent(bool wait) override {
            while (true) {
                if (callbackError) {
                    std::rethrow_exception(callbackError);
                }
                if (auto event = takeEvent()) {
                    return event;
                }
                MSG message{};
                if (wait) {
                    const auto result = GetMessageW(&message, nullptr, 0, 0);
                    if (result == -1) {
                        throw std::runtime_error("Cannot read Win32 messages");
                    }
                    if (result == 0) {
                        return NativeWindowEvent{NativeWindowEvent::Type::closeRequested};
                    }
                } else if (!PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                    return std::nullopt;
                }
                if (message.message == WM_QUIT) {
                    return NativeWindowEvent{NativeWindowEvent::Type::closeRequested};
                }
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }

        void setWebLinkDropHandler(WebLinkDropHandler handler) override {
            if (webLinkDropRegistered) {
                return;
            }
            const auto release = [](Win32LinkDropTarget *target) { target->Release(); };
            const std::unique_ptr<Win32LinkDropTarget, decltype(release)> target{
                new Win32LinkDropTarget{window, std::move(handler)},
                release};
            if (FAILED(OleInitialize(nullptr))) {
                throw std::runtime_error{"Cannot initialize Win32 drag and drop"};
            }
            if (FAILED(RegisterDragDrop(window, target.get()))) {
                OleUninitialize();
                throw std::runtime_error{"Cannot register the Win32 drop target"};
            }
            webLinkDropRegistered = true;
        }

        WindowHandles handles() const override { return {WindowSystem::win32, GetModuleHandleW(nullptr), window}; }

        std::optional<WindowSize> getConfiguredSize() const override {
            RECT client{};
            if (!GetClientRect(window, &client)) return std::nullopt;
            return WindowSize{static_cast<int>(client.right), static_cast<int>(client.bottom)};
        }

        void requestClipboardText(std::function<void(std::string)> receive) override {
            if (!OpenClipboard(window)) {
                return;
            }
            const auto close = [](void *) { CloseClipboard(); };
            const std::unique_ptr<void, decltype(close)> clipboard{this, close};
            const auto memory = GetClipboardData(CF_UNICODETEXT);
            if (!memory) {
                return;
            }
            const auto *wide = static_cast<const wchar_t *>(GlobalLock(memory));
            if (!wide) {
                return;
            }
            const auto unlock = [memory](const wchar_t *) { GlobalUnlock(memory); };
            const std::unique_ptr<const wchar_t, decltype(unlock)> locked{wide, unlock};
            const auto capacity = GlobalSize(memory) / sizeof(wchar_t);
            const auto *end = std::find(wide, wide + capacity, L'\0');
            if (end == wide + capacity || end - wide > std::numeric_limits<int>::max()) {
                return;
            }
            const auto length = static_cast<int>(end - wide);
            const auto
                size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, length, nullptr, 0, nullptr, nullptr);
            if (size <= 0) {
                return;
            }
            std::string text(static_cast<std::size_t>(size), '\0');
            if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, length, text.data(), size, nullptr, nullptr) >
                0) {
                std::size_t written = 0;
                for (std::size_t index = 0; index < text.size(); ++index) {
                    if (text[index] != '\r' || index + 1 == text.size() || text[index + 1] != '\n') {
                        text[written++] = text[index];
                    }
                }
                text.resize(written);
                receive(std::move(text));
            }
        }

        void setTitle(const std::string &title) override { SetWindowTextW(window, wideTitle(title).c_str()); }

        void setClipboardText(const std::string &text) override {
            std::string normalized;
            normalized.reserve(text.size());
            for (std::size_t index{}; index < text.size(); ++index) {
                if (text[index] == '\n' && (index == 0 || text[index - 1] != '\r')) {
                    normalized += '\r';
                }
                normalized += text[index];
            }
            if (normalized.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                return;
            }
            const auto length = static_cast<int>(normalized.size());
            const auto size = MultiByteToWideChar(CP_UTF8, 0, normalized.data(), length, nullptr, 0);
            if (length != 0 && size == 0) {
                return;
            }
            const auto memory = GlobalAlloc(GMEM_MOVEABLE, (static_cast<std::size_t>(size) + 1) * sizeof(wchar_t));
            if (!memory) {
                return;
            }
            auto *wide = static_cast<wchar_t *>(GlobalLock(memory));
            if (!wide) {
                GlobalFree(memory);
                return;
            }
            if (size != 0) {
                MultiByteToWideChar(CP_UTF8, 0, normalized.data(), length, wide, size);
            }
            wide[size] = L'\0';
            GlobalUnlock(memory);

            if (!OpenClipboard(window)) {
                GlobalFree(memory);
                return;
            }
            const auto published = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory);
            CloseClipboard();
            if (!published) {
                GlobalFree(memory);
            }
        }

        void setMouseCursor(MouseCursor cursor) override {
            mouseCursor = cursor;
            const auto dpi = GetDpiForWindow(window);
            const auto width = dpi ? GetSystemMetricsForDpi(SM_CXCURSOR, dpi) : GetSystemMetrics(SM_CXCURSOR);
            const auto size = std::clamp(width > 0 ? width : DEFAULT_CURSOR_SIZE, 1, MAX_CURSOR_SIZE);
            auto [entry, inserted] = cursors.try_emplace({cursorSet, cursor, size}, nullptr);
            if (inserted) {
                if (const auto image = getCursorImage(cursorSet, cursor, size)) {
                    entry->second = createIcon({image->size, image->size}, image->pixels, image.get());
                }
            }
            if (entry->second) {
                SetCursor(entry->second);
                return;
            }
            unsigned int resource = 32512;
            switch (cursor) {
            case MouseCursor::resizeHorizontal:
                resource = 32644;
                break;
            case MouseCursor::resizeVertical:
                resource = 32645;
                break;
            case MouseCursor::hand:
                resource = 32649;
                break;
            case MouseCursor::resizeDiagonalNWSE:
                resource = 32642;
                break;
            case MouseCursor::dragMove:
                resource = 32646;
                break;
            case MouseCursor::dragShortcut:
            case MouseCursor::dragCopy:
                resource = 32515;
                break;
            case MouseCursor::dragForbidden:
                resource = 32648;
                break;
            case MouseCursor::text:
                resource = 32513;
                break;
            case MouseCursor::wait:
                resource = 32514;
                break;
            case MouseCursor::arrow:
                break;
            }
            SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(resource)));
        }

    private:
        HWND window = nullptr;
        HICON icon = nullptr;
        std::map<std::tuple<std::string, MouseCursor, int>, HCURSOR> cursors;
        bool webLinkDropRegistered{};
        wchar_t highSurrogate = 0;
        std::exception_ptr callbackError;
        int width;
        int height;
        bool desktop;
        bool handleAltF4AsKey;

        using Type = NativeWindowEvent::Type;

        static RECT primaryMonitorBounds() {
            const auto monitor = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
            MONITORINFO info{};
            info.cbSize = sizeof(info);
            if (!GetMonitorInfoW(monitor, &info)) {
                throw std::runtime_error("Cannot get Win32 fullscreen monitor bounds");
            }
            return info.rcMonitor;
        }

        static HICON createIcon(
            WindowSize size,
            std::span<const std::uint32_t> pixels,
            const CursorImage *cursor = nullptr) {
            const auto [width, height] = size;
            BITMAPINFO bitmap{};
            bitmap.bmiHeader.biSize = sizeof(bitmap.bmiHeader);
            bitmap.bmiHeader.biWidth = width;
            bitmap.bmiHeader.biHeight = -height;
            bitmap.bmiHeader.biPlanes = 1;
            bitmap.bmiHeader.biBitCount = 32;
            bitmap.bmiHeader.biCompression = BI_RGB;

            void *data = nullptr;
            const auto color = CreateDIBSection(nullptr, &bitmap, DIB_RGB_COLORS, &data, nullptr, 0);
            if (!color) {
                return nullptr;
            }
            std::ranges::copy(pixels, static_cast<std::uint32_t *>(data));
            const std::array<std::uint8_t, 256 * 256 / 8> maskData{};
            const auto mask = CreateBitmap(width, height, 1, 1, maskData.data());
            if (!mask) {
                DeleteObject(color);
                return nullptr;
            }

            ICONINFO info{};
            info.fIcon = cursor == nullptr;
            if (cursor) {
                info.xHotspot = cursor->hotX;
                info.yHotspot = cursor->hotY;
            }
            info.hbmMask = mask;
            info.hbmColor = color;
            const auto result = CreateIconIndirect(&info);
            DeleteObject(mask);
            DeleteObject(color);
            return result;
        }

        static KeyModifiers modifiers() {
            const auto down = [](int key) { return GetKeyState(key) < 0; };
            const auto ctrl = down(VK_CONTROL);
            const auto altGr = ctrl && down(VK_RMENU);
            return {
                ctrl && !altGr,
                down(VK_SHIFT),
                altGr ? down(VK_LMENU) : down(VK_MENU),
                down(VK_LWIN) || down(VK_RWIN),
                (GetKeyState(VK_CAPITAL) & 1) != 0,
                (GetKeyState(VK_NUMLOCK) & 1) != 0};
        }

        static KeyCode keyCode(
            WPARAM key,
            LPARAM flags) {
            const auto scan = static_cast<unsigned int>((flags >> 16) & 0xff);
            const bool extended = (flags & (1L << 24)) != 0;
            unsigned int code = 0;
            if (key >= VK_F13 && key <= VK_F24) {
                code = 183 + static_cast<unsigned int>(key - VK_F13);
            } else if (key == VK_PAUSE) {
                code = 119;
            } else if (key == VK_SNAPSHOT) {
                return KeyCode::printScreen;
            } else if (key == VK_NUMLOCK) {
                code = 69;
            } else if (!extended && scan <= 88) {
                code = scan;
            } else if (extended) {
                switch (scan) {
                case 0x1c:
                    code = 96;
                    break; // Keypad Enter
                case 0x1d:
                    code = 97;
                    break; // Right Ctrl
                case 0x35:
                    code = 98;
                    break; // Keypad Divide
                case 0x38:
                    code = 100;
                    break; // Right Alt
                case 0x47:
                    code = 102;
                    break; // Home
                case 0x48:
                    code = 103;
                    break; // Up
                case 0x49:
                    code = 104;
                    break; // Page Up
                case 0x4b:
                    code = 105;
                    break; // Left
                case 0x4d:
                    code = 106;
                    break; // Right
                case 0x4f:
                    code = 107;
                    break; // End
                case 0x50:
                    code = 108;
                    break; // Down
                case 0x51:
                    code = 109;
                    break; // Page Down
                case 0x52:
                    code = 110;
                    break; // Insert
                case 0x53:
                    code = 111;
                    break; // Delete
                case 0x5b:
                    code = 125;
                    break; // Left Super
                case 0x5c:
                    code = 126;
                    break; // Right Super
                case 0x5d:
                    code = 127;
                    break; // Menu
                }
            }
            return static_cast<KeyCode>(code);
        }

        static Mouse mouseEvent(
            HWND window,
            UINT message,
            WPARAM buttons,
            LPARAM position) {
            POINT point{GET_X_LPARAM(position), GET_Y_LPARAM(position)};
            Mouse mouse{};
            mouse.modifiers = modifiers();
            switch (message) {
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
                mouse.button = MouseButton::left;
                break;
            case WM_MBUTTONDOWN:
            case WM_MBUTTONUP:
                mouse.button = MouseButton::middle;
                break;
            case WM_RBUTTONDOWN:
            case WM_RBUTTONUP:
                mouse.button = MouseButton::right;
                break;
            case WM_XBUTTONDOWN:
            case WM_XBUTTONUP:
                mouse.button = GET_XBUTTON_WPARAM(buttons) == XBUTTON1 ? MouseButton::back : MouseButton::forward;
                break;
            case WM_MOUSEWHEEL:
                ScreenToClient(window, &point);
                mouse.scrollY = -double(GET_WHEEL_DELTA_WPARAM(buttons)) / WHEEL_DELTA;
                break;
            case WM_MOUSEHWHEEL:
                ScreenToClient(window, &point);
                mouse.scrollX = double(GET_WHEEL_DELTA_WPARAM(buttons)) / WHEEL_DELTA;
                break;
            }
            mouse.x = point.x;
            mouse.y = point.y;
            return mouse;
        }

        static std::wstring wideTitle(const std::string &title) {
            if (title.empty()) {
                return {};
            }
            if (title.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                throw std::invalid_argument("Win32 window title is too long");
            }
            const auto length = static_cast<int>(title.size());
            const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, title.data(), length, nullptr, 0);
            if (!size) {
                throw std::invalid_argument("Invalid UTF-8 window title");
            }
            std::wstring wide(size, L'\0');
            if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, title.data(), length, wide.data(), size)) {
                throw std::runtime_error("Cannot convert Win32 window title");
            }
            return wide;
        }

        static ATOM windowClass() {
            static const ATOM atom = [] {
                WNDCLASSW definition{};
                definition.lpfnWndProc = windowProc;
                definition.hInstance = GetModuleHandleW(nullptr);
                definition.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); // IDC_ARROW
                definition.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
                definition.lpszClassName = L"EtabliNativeWindow";
                return RegisterClassW(&definition);
            }();
            if (!atom) {
                throw std::runtime_error("Cannot register Win32 window class");
            }
            return atom;
        }

        static LRESULT CALLBACK windowProc(
            HWND window,
            UINT message,
            WPARAM wParam,
            LPARAM lParam) {
            if (message == WM_NCCREATE) {
                const auto *creation = reinterpret_cast<const CREATESTRUCTW *>(lParam);
                SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
            }
            auto *self = reinterpret_cast<Win32Window *>(GetWindowLongPtrW(window, GWLP_USERDATA));
            if (self) {
                try {
                    switch (message) {
                    case WM_KEYDOWN:
                    case WM_KEYUP:
                    case WM_SYSKEYDOWN:
                    case WM_SYSKEYUP: {
                        const auto type = message == WM_KEYDOWN || message == WM_SYSKEYDOWN ? Type::keyPressed
                                                                                            : Type::keyReleased;
                        const auto symbol = MapVirtualKeyW(static_cast<UINT>(wParam), MAPVK_VK_TO_CHAR) & 0x7fffffffu;
                        const auto keyModifiers = modifiers();
                        self->events.push({.type = type, .key = {keyCode(wParam, lParam), keyModifiers, symbol}});
                        if (message == WM_SYSKEYDOWN && wParam == VK_F4 && self->handleAltF4AsKey && keyModifiers.alt &&
                            !keyModifiers.ctrl && !keyModifiers.shift && !keyModifiers.super) {
                            return 0;
                        }
                        break;
                    }
                    case WM_SETCURSOR:
                        if (LOWORD(lParam) == HTCLIENT) {
                            self->setMouseCursor(self->mouseCursor);
                            return TRUE;
                        }
                        break;
                    case WM_CHAR: {
                        const auto unit = static_cast<wchar_t>(wParam);
                        if (unit >= 0xd800 && unit <= 0xdbff) {
                            self->highSurrogate = unit;
                        } else {
                            const auto high = std::exchange(self->highSurrogate, wchar_t{});
                            if (unit >= 0xdc00 && unit <= 0xdfff && high) {
                                self->queueTextInput(0x10000 + ((high - 0xd800) << 10) + unit - 0xdc00);
                            } else {
                                self->queueTextInput(unit);
                            }
                        }
                        return 0;
                    }
                    case WM_CAPTURECHANGED:
                        self->events.push({Type::fileDragCancelled});
                        return 0;
                    case WM_MOUSEMOVE:
                        self->events.push(
                            {.type = Type::mouseMoved, .mouse = mouseEvent(window, message, wParam, lParam)});
                        return 0;
                    case WM_MOUSEWHEEL:
                    case WM_MOUSEHWHEEL:
                        self->events.push(
                            {.type = Type::mouseScrolled, .mouse = mouseEvent(window, message, wParam, lParam)});
                        return 0;
                    case WM_LBUTTONDOWN:
                    case WM_MBUTTONDOWN:
                    case WM_RBUTTONDOWN:
                    case WM_XBUTTONDOWN:
                    case WM_LBUTTONUP:
                    case WM_MBUTTONUP:
                    case WM_RBUTTONUP:
                    case WM_XBUTTONUP: {
                        const bool pressed = message == WM_LBUTTONDOWN || message == WM_MBUTTONDOWN ||
                                             message == WM_RBUTTONDOWN || message == WM_XBUTTONDOWN;
                        if (pressed) {
                            SetCapture(window);
                        }
                        self->events.push(
                            {.type = pressed ? Type::mouseButtonPressed : Type::mouseButtonReleased,
                             .mouse = mouseEvent(window, message, wParam, lParam)});
                        if (!pressed &&
                            !(wParam & (MK_LBUTTON | MK_MBUTTON | MK_RBUTTON | MK_XBUTTON1 | MK_XBUTTON2)) &&
                            GetCapture() == window) {
                            ReleaseCapture();
                        }
                        return message == WM_XBUTTONDOWN || message == WM_XBUTTONUP ? TRUE : 0;
                    }
                    case WM_DEVICECHANGE:
                        self->events.push({Type::storageChanged});
                        break;
                    case WM_CLOSE:
                        self->events.push({NativeWindowEvent::Type::closeRequested});
                        return 0;
                    case WM_DISPLAYCHANGE:
                        if (self->desktop) {
                            const auto bounds = primaryMonitorBounds();
                            SetWindowPos(
                                window,
                                nullptr,
                                bounds.left,
                                bounds.top,
                                bounds.right - bounds.left,
                                bounds.bottom - bounds.top,
                                SWP_NOACTIVATE | SWP_NOZORDER);
                        }
                        break;
                    case WM_SIZE: {
                        RECT client{};
                        if (GetClientRect(window, &client) &&
                            (client.right != self->width || client.bottom != self->height)) {
                            self->width = client.right;
                            self->height = client.bottom;
                            self->events.push({NativeWindowEvent::Type::resized, self->width, self->height});
                        }
                        return 0;
                    }
                    case WM_NCDESTROY:
                        self->window = nullptr;
                        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
                        break;
                    }
                } catch (...) {
                    self->callbackError = std::current_exception();
                }
            }
            return DefWindowProcW(window, message, wParam, lParam);
        }
    };
}
