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

export module etabli.ui.key_chord;

import std;
import etabli.window_event;

export namespace etabli {
    struct KeyChord {
        std::variant<KeyCode, char32_t> key;
        KeyModifiers modifiers{};

        static std::optional<KeyChord> fromInput(const Key &input);
        bool matches(const Key &input) const;
        std::string shortcut() const;
    };

    char32_t upperAscii(char32_t symbol);
    unsigned modifierMask(const KeyModifiers &modifiers);
    std::optional<KeyChord> decodeChord(const std::string &value);
    std::string encodeChord(const std::optional<KeyChord> &chord);
}
