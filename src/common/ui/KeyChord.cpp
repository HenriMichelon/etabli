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

module etabli.ui.key_chord;

import std;
import etabli.window_event;

namespace etabli {
    namespace {
        constexpr auto spaceKey = static_cast<KeyCode>(57);
        constexpr auto slashKey = static_cast<KeyCode>(53);
    }

    unsigned modifierMask(const KeyModifiers &modifiers) {
        return static_cast<unsigned>(modifiers.ctrl) | (static_cast<unsigned>(modifiers.shift) << 1) |
               (static_cast<unsigned>(modifiers.alt) << 2) | (static_cast<unsigned>(modifiers.super) << 3);
    }

    char32_t upperAscii(const char32_t symbol) {
        return symbol >= U'a' && symbol <= U'z' ? symbol - U'a' + U'A' : symbol;
    }

    static bool matchesKeyChord(
        const std::variant<
            KeyCode,
            char32_t> &key,
        const KeyModifiers &modifiers,
        const Key &input) {
        const auto &actual = input.modifiers;
        if (actual.ctrl != modifiers.ctrl || actual.shift != modifiers.shift || actual.alt != modifiers.alt ||
            actual.super != modifiers.super) {
            return false;
        }
        if (const auto code = std::get_if<KeyCode>(&key)) {
            return input.code == *code;
        }
        return upperAscii(input.symbol) == upperAscii(std::get<char32_t>(key));
    }

    std::optional<KeyChord> decodeChord(const std::string &value) {
        if (value.size() < 4 || (value[0] != 's' && value[0] != 'k') || value[1] < 'A' || value[1] > 'P' ||
            value[2] != ':') {
            return {};
        }
        unsigned code{};
        const auto end = value.data() + value.size();
        const auto parsed = std::from_chars(value.data() + 3, end, code);
        if (parsed.ec != std::errc{} || parsed.ptr != end || code == 0 ||
            (value[0] == 's' && (code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)))) {
            return {};
        }
        const auto mask = value[1] - 'A';
        KeyChord chord{static_cast<KeyCode>(code), {bool(mask & 1), bool(mask & 2), bool(mask & 4), bool(mask & 8)}};
        if (value[0] == 's') {
            chord.key = static_cast<char32_t>(code);
        }
        return chord;
    }

    std::string encodeChord(const std::optional<KeyChord> &chord) {
        if (!chord) {
            return {};
        }
        return std::visit(
            [&chord](const auto key) {
                const auto type = std::is_same_v<std::remove_cv_t<decltype(key)>, char32_t> ? 's' : 'k';
                return std::format(
                    "{}{}:{}",
                    type,
                    static_cast<char>('A' + modifierMask(chord->modifiers)),
                    static_cast<unsigned>(key));
            },
            chord->key);
    }

    std::optional<KeyChord> KeyChord::fromInput(const Key &input) {
        switch (static_cast<unsigned>(input.code)) {
        case 0:
        case 29:
        case 42:
        case 54:
        case 56:
        case 58:
        case 69:
        case 97:
        case 100:
        case 125:
        case 126:
            return {};
        default:
            break;
        }
        if (input.symbol >= U' ' && input.symbol != U'\x7f') {
            if (!input.modifiers.super && !input.modifiers.ctrl && !input.modifiers.alt) {
                return {};
            }
            return KeyChord{upperAscii(input.symbol), input.modifiers};
        }
        return KeyChord{input.code, input.modifiers};
    }

    bool KeyChord::matches(const Key &input) const { return matchesKeyChord(key, modifiers, input); }

    std::string KeyChord::shortcut() const {
        std::string label;
        if (const auto character = std::get_if<char32_t>(&key)) {
            const auto symbol = upperAscii(*character);
            if (symbol == U' ') {
                label = "Space";
            } else if (symbol >= U'!' && symbol <= U'~') {
                label.push_back(static_cast<char>(symbol));
            } else {
                label = std::format("U+{:04X}", static_cast<unsigned>(symbol));
            }
        } else {
            const auto code = std::get<KeyCode>(key);
            switch (code) {
            case KeyCode::escape:
                label = "Esc";
                break;
            case KeyCode::backspace:
                label = "Backspace";
                break;
            case KeyCode::tab:
                label = "Tab";
                break;
            case KeyCode::enter:
                label = "Enter";
                break;
            case KeyCode::keypadEnter:
                label = "Num Enter";
                break;
            case KeyCode::home:
                label = "Home";
                break;
            case KeyCode::end:
                label = "End";
                break;
            case KeyCode::up:
                label = "Up";
                break;
            case KeyCode::down:
                label = "Down";
                break;
            case KeyCode::left:
                label = "Left";
                break;
            case KeyCode::right:
                label = "Right";
                break;
            case KeyCode::pageUp:
                label = "Page Up";
                break;
            case KeyCode::pageDown:
                label = "Page Down";
                break;
            case KeyCode::printScreen:
                label = "Print Screen";
                break;
            case KeyCode::insert:
                label = "Insert";
                break;
            case KeyCode::deleteKey:
                label = "Delete";
                break;
            default:
                if (code >= KeyCode::f1 && code <= KeyCode::f10) {
                    label = std::format("F{}", static_cast<unsigned>(code) - static_cast<unsigned>(KeyCode::f1) + 1);
                } else if (code == KeyCode::f11 || code == KeyCode::f12) {
                    label = code == KeyCode::f11 ? "F11" : "F12";
                } else if (code == spaceKey) {
                    label = "Space";
                } else if (code == slashKey) {
                    label = "Slash";
                } else {
                    label = std::format("Key {}", static_cast<unsigned>(code));
                }
                break;
            }
        }
        std::string prefix;
        if (modifiers.ctrl) {
            prefix += "Ctrl+";
        }
        if (modifiers.shift) {
            prefix += "Shift+";
        }
        if (modifiers.alt) {
            prefix += "Alt+";
        }
        if (modifiers.super) {
            prefix += "Super+";
        }
        return prefix + label;
    }

}
