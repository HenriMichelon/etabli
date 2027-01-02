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

export module etabli.window_event;

import std;
import etabli.event_manager;
import etabli.signal_manager;
import etabli.types;

export namespace etabli {
    struct WindowSize {
        int width;
        int height;
    };

    struct KeyModifiers {
        bool ctrl = false;
        bool shift = false;
        bool alt = false;
        bool super = false;
        bool capsLock = false;
        bool numLock = false;
    };

    // Physical key codes use the Linux input-event numbering.
    enum class KeyCode : unsigned int {
        unknown = 0,
        escape = 1,
        backspace = 14,
        tab = 15,
        q = 16,
        p = 25,
        enter = 28,
        a = 30,
        leftShift = 42,
        x = 45,
        c = 46,
        v = 47,
        rightShift = 54,
        f1 = 59,
        f2 = 60,
        f3 = 61,
        f4 = 62,
        f5 = 63,
        f6 = 64,
        f7 = 65,
        f8 = 66,
        f9 = 67,
        f10 = 68,
        f11 = 87,
        f12 = 88,
        keypadEnter = 96,
        printScreen = 99,
        home = 102,
        up = 103,
        pageUp = 104,
        left = 105,
        right = 106,
        end = 107,
        down = 108,
        pageDown = 109,
        insert = 110,
        deleteKey = 111,
    };

    struct Key {
        KeyCode code = KeyCode::unknown;
        KeyModifiers modifiers;
        // Unicode symbol for the key, or zero when it has no character.
        char32_t symbol = 0;
    };

    struct GlobalShortcutInput {
        unique_id windowId;
        const Key &key;
        bool &handled;
    };

    enum class MouseButton { unknown = 0, left = 1, middle = 2, right = 4, back = 8, forward = 16, wheel = 32 };

    enum class MouseCursor {
        arrow,
        resizeHorizontal,
        resizeVertical,
        dragMove,
        dragCopy,
        dragShortcut,
        dragForbidden,
        resizeDiagonalNWSE,
        hand,
        text,
        wait
    };

    constexpr MouseCursor fileDragMouseCursor(
        bool accepted,
        bool copy) {
        if (!accepted) {
            return MouseCursor::dragForbidden;
        }
        return copy ? MouseCursor::dragCopy : MouseCursor::dragMove;
    }

    struct Mouse {
        double x = 0;
        double y = 0;
        KeyModifiers modifiers;
        MouseButton button = MouseButton::unknown;
        // Positive deltas scroll right and down.
        double scrollX = 0;
        double scrollY = 0;
    };

    struct WindowEvent {
        inline static const Event<> CLOSE_REQUESTED;
        inline static const Event<WindowSize> RESIZED;
        inline static const Event<> STORAGE_CHANGED;
    };

    struct KeyEvent {
        inline static const Signal<GlobalShortcutInput> GLOBAL_SHORTCUT;
        inline static const Event<Key> KEY_PRESSED;
        inline static const Event<Key> KEY_RELEASED;
        inline static const Event<std::string> TEXT_INPUT;
    };

    struct MouseEvent {
        inline static const Event<Mouse> MOUSE_MOVED;
        inline static const Event<Mouse> MOUSE_BUTTON_PRESSED;
        inline static const Event<Mouse> MOUSE_BUTTON_RELEASED;
        inline static const Event<Mouse> MOUSE_SCROLLED;
    };
}
