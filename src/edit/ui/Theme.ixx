export module etabli.edit.ui.theme;

import etabli.geometry_2d;

export namespace etabli::edit {
    class Theme {
    public:
        const char *INSET_CONTAINER{"style=LOWERED"};
        float COMPACT_PADDING{3.0f};
        float SECONDARY_TEXT_SCALE{0.75f};
        Color SECONDARY_TEXT_COLOR{0.55f, 0.61f, 0.69f, 1.0f};
        float SEPARATOR_WIDTH{8.0f};
        Color SEPARATOR_COLOR{0.23f, 0.27f, 0.34f, 1.0f};
        float ICON_SCALE{0.65f};
        float ICON_STROKE_WIDTH{1.5f};

        static Theme load();
    };
}
