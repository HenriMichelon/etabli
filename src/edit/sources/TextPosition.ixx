export module etabli.edit.sources.text_position;

import std;

export namespace etabli::edit {
    struct TextPosition {
        std::size_t line{0};
        std::size_t column{0};

        bool operator==(const TextPosition &other) const = default;
        auto operator<=>(const TextPosition &other) const = default;
    };
}
