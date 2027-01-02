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
#include <windows.h>

module etabli.app.global_shortcuts;

import std;
import etabli.window_manager;
import etabli.context;
import etabli.event_manager;
import etabli.ui.key_chord;
import etabli.window_event;
import etabli.window_handles;

namespace etabli {
    struct GlobalShortcuts::Backend {
        HWND window{};
        HWND previousWindow{};
        Activations activated;
        std::array<std::string, Bindings{}.size()> encoded;
        Bindings fallback;
        HHOOK hook{};
        DWORD pressed{};
        bool cycleTabPressed{};
        bool cycling{};
        bool desktopSession;
        inline static Backend *hookOwner{};

        Backend(bool desktopSession) : desktopSession(desktopSession) {
            constexpr auto name = L"EtabliGlobalShortcuts";
            const auto instance = GetModuleHandleW(nullptr);
            WNDCLASSW type{};
            type.lpfnWndProc = handleMessage;
            type.hInstance = instance;
            type.lpszClassName = name;
            if (RegisterClassW(&type) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
                window = CreateWindowExW(0, name, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, instance, this);
            }
            if (desktopSession && window) {
                updateHook();
            }
        }

        ~Backend() {
            if (hook) {
                UnhookWindowsHookEx(hook);
                hookOwner = nullptr;
            }
            if (window) {
                for (std::size_t slot = 0; slot < fallback.size(); ++slot) {
                    UnregisterHotKey(window, static_cast<int>(slot + 1));
                }
                DestroyWindow(window);
            }
        }

        static LRESULT CALLBACK handleMessage(
            HWND window,
            UINT message,
            WPARAM wParam,
            LPARAM lParam) {
            if (message == WM_NCCREATE) {
                const auto *creation = reinterpret_cast<const CREATESTRUCTW *>(lParam);
                SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
            }
            if (message == WM_HOTKEY) {
                auto *self = reinterpret_cast<Backend *>(GetWindowLongPtrW(window, GWLP_USERDATA));
                if (self && wParam > 0 && wParam <= self->activated.size()) {
                    self->activated.set(wParam - 1);
                }
                return 0;
            }
            return DefWindowProcW(window, message, wParam, lParam);
        }

        static LRESULT CALLBACK handleReservedShortcut(
            int code,
            WPARAM message,
            LPARAM data) {
            if (code != HC_ACTION || !hookOwner) {
                return CallNextHookEx(nullptr, code, message, data);
            }
            const auto &event = *reinterpret_cast<const KBDLLHOOKSTRUCT *>(data);
            auto &state = *hookOwner;
            if (event.flags & LLKHF_INJECTED) {
                return CallNextHookEx(nullptr, code, message, data);
            }
            if (state.desktopSession && state.handleWindowCycle(event)) {
                return 1;
            }
            if (event.vkCode == state.pressed) {
                if (event.flags & LLKHF_UP) {
                    state.pressed = 0;
                }
                return 1;
            }
            if (event.flags & LLKHF_UP) {
                return CallNextHookEx(nullptr, code, message, data);
            }
            const auto down = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
            const KeyModifiers modifiers{
                .ctrl = down(VK_CONTROL),
                .shift = down(VK_SHIFT),
                .alt = down(VK_MENU),
                .super = down(VK_LWIN) || down(VK_RWIN)};
            for (std::size_t slot = 0; slot < state.fallback.size(); ++slot) {
                const auto &chord = state.fallback[slot];
                if (chord && virtualKey(*chord) == event.vkCode &&
                    modifierMask(chord->modifiers) == modifierMask(modifiers)) {
                    state.pressed = event.vkCode;
                    state.activated.set(slot);
                    if (slot == desktopSlot && isShowDesktopChord(event.vkCode, modifiers)) {
                        maskMenu();
                    }
                    return 1;
                }
            }
            return CallNextHookEx(nullptr, code, message, data);
        }

        static void maskMenu() {
            constexpr WORD unassignedKey = 0xe8;
            INPUT mask[2]{};
            mask[0].type = INPUT_KEYBOARD;
            mask[0].ki.wVk = unassignedKey;
            mask[1] = mask[0];
            mask[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(2, mask, sizeof(INPUT));
        }

        bool handleWindowCycle(const KBDLLHOOKSTRUCT &event) {
            const auto up = (event.flags & LLKHF_UP) != 0;
            const auto down = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
            if (event.vkCode == VK_TAB && cycleTabPressed) {
                if (up) {
                    cycleTabPressed = false;
                }
                return true;
            }
            try {
                if (up && cycling && (event.vkCode == VK_LMENU || event.vkCode == VK_RMENU) &&
                    !down(event.vkCode == VK_LMENU ? VK_RMENU : VK_LMENU)) {
                    ctx().events.push(CYCLE_WINDOWS, WindowCycleInput::COMMIT);
                    cycling = false;
                }
                if (up || event.vkCode != VK_TAB || !(event.flags & LLKHF_ALTDOWN) || down(VK_CONTROL) ||
                    down(VK_LWIN) || down(VK_RWIN)) {
                    return false;
                }
                ctx().events.push(CYCLE_WINDOWS, down(VK_SHIFT) ? WindowCycleInput::PREVIOUS : WindowCycleInput::NEXT);
                if (!cycling) {
                    maskMenu();
                }
                cycling = true;
                cycleTabPressed = true;
                return true;
            } catch (...) {
                return false;
            }
        }

        static bool isShowDesktopChord(
            UINT key,
            const KeyModifiers &modifiers) {
            return key == VK_TAB && modifiers.super && !modifiers.ctrl && !modifiers.shift && !modifiers.alt;
        }

        void updateHook() {
            const bool needed = desktopSession ||
                                std::ranges::any_of(fallback, [](const auto &chord) { return chord.has_value(); });
            if (needed && !hook) {
                hook = SetWindowsHookExW(WH_KEYBOARD_LL, handleReservedShortcut, GetModuleHandleW(nullptr), 0);
                if (hook) {
                    hookOwner = this;
                }
            } else if (!needed && hook) {
                UnhookWindowsHookEx(hook);
                hook = nullptr;
                hookOwner = nullptr;
                pressed = 0;
            }
        }

        static UINT virtualKey(const KeyChord &chord) {
            if (const auto code = std::get_if<KeyCode>(&chord.key)) {
                switch (*code) {
                case KeyCode::printScreen:
                    return VK_SNAPSHOT;
                case KeyCode::left:
                    return VK_LEFT;
                case KeyCode::right:
                    return VK_RIGHT;
                case KeyCode::up:
                    return VK_UP;
                case KeyCode::down:
                    return VK_DOWN;
                default:
                    break;
                }
                for (UINT key = 1; key < 255; ++key) {
                    const auto scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC_EX);
                    if (scan != 0 && scan == static_cast<unsigned>(*code)) {
                        return key;
                    }
                }
                return 0;
            }
            const auto symbol = std::get<char32_t>(chord.key);
            const auto mapped = symbol <= 0xffff ? VkKeyScanW(static_cast<wchar_t>(symbol)) : -1;
            return mapped == -1 ? 0 : mapped & 0xff;
        }
    };

    GlobalShortcuts::GlobalShortcuts(
        WindowSystem,
        bool desktopSession)
        : backend{std::make_unique<Backend>(desktopSession)} {}
    GlobalShortcuts::~GlobalShortcuts() = default;

    GlobalShortcuts::Activations GlobalShortcuts::poll(const Bindings &bindings) {
        if (!backend->window) {
            return {};
        }
        decltype(backend->encoded) encoded;
        std::ranges::transform(bindings, encoded.begin(), [](const auto &chord) { return encodeChord(chord); });
        if (encoded != backend->encoded) {
            backend->encoded = encoded;
            backend->fallback = {};
            for (std::size_t slot = 0; slot < bindings.size(); ++slot) {
                UnregisterHotKey(backend->window, static_cast<int>(slot + 1));
                if (const auto &chord = bindings[slot]) {
                    const auto key = Backend::virtualKey(*chord);
                    const auto &modifiers = chord->modifiers;
                    if (slot == desktopSlot && Backend::isShowDesktopChord(key, modifiers)) {
                        if (backend->desktopSession) {
                            backend->fallback[slot] = chord;
                        }
                        continue;
                    }
                    if (key && !RegisterHotKey(
                                   backend->window,
                                   static_cast<int>(slot + 1),
                                   MOD_NOREPEAT | (modifiers.ctrl ? MOD_CONTROL : 0) | (modifiers.alt ? MOD_ALT : 0) |
                                       (modifiers.shift ? MOD_SHIFT : 0) | (modifiers.super ? MOD_WIN : 0),
                                   key)) {
                        backend->fallback[slot] = chord;
                    }
                }
            }
            backend->updateHook();
        }
        return std::exchange(backend->activated, {});
    }

    void GlobalShortcuts::showDesktop(WindowHandles target) {
        const auto desktop = static_cast<HWND>(target.window);
        if (!backend || !desktop) {
            return;
        }

        const auto foreground = GetForegroundWindow();
        auto window = desktop;
        if (foreground == desktop) {
            window = std::exchange(backend->previousWindow, nullptr);
            if (!window || !IsWindow(window)) {
                return;
            }
        } else {
            backend->previousWindow = foreground;
        }

        if (IsIconic(window)) {
            ShowWindow(window, SW_RESTORE);
        }
        SetForegroundWindow(window);
    }
}
