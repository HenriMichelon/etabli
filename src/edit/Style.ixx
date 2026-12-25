export module etabli.edit.style;

import etabli.geometry_2d;

export namespace etabli::edit::style {
    inline constexpr char INSET_CONTAINER[] = "style=LOWERED";
    inline constexpr float COMPACT_PADDING{3.0f};
    inline constexpr float SECONDARY_TEXT_SCALE{0.75f};
    inline constexpr Color SECONDARY_TEXT_COLOR{0.55f, 0.61f, 0.69f, 1.0f};
    inline constexpr float SEPARATOR_WIDTH{8.0f};
    inline constexpr Color SEPARATOR_COLOR{0.23f, 0.27f, 0.34f, 1.0f};
}
