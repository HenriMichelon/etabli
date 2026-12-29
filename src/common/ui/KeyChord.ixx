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
