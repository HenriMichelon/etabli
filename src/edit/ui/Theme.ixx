export module etabli.edit.ui.theme;

import etabli.geometry_2d;

export namespace etabli::edit {
    struct GitMarkerColors {
        Color added{0.37438021f, 0.66261659f, 0.26309576f, 1.0f};
        Color modified{0.19773594f, 0.59779852f, 0.71362731f, 1.0f};
        Color deleted{0.95f, 0.32f, 0.34f, 1.0f};
        Color untracked{0.89869003f, 0.37438021f, 0.17281066f, 1.0f};
    };

    class Theme {
    public:
        static constexpr float TREEVIEW_FONT_SCALE{0.56f};
        static constexpr float LOG_FONT_SCALE{0.56f};

        const char *INSET_CONTAINER{"style=LOWERED"};
        float COMPACT_PADDING{3.0f};
        float SECONDARY_TEXT_SCALE{0.75f};
        Color SECONDARY_TEXT_COLOR{0.55f, 0.61f, 0.69f, 1.0f};
        float SEPARATOR_WIDTH{8.0f};
        Color SEPARATOR_COLOR{0.23f, 0.27f, 0.34f, 1.0f};
        float ICON_SCALE{0.65f};
        float ICON_STROKE_WIDTH{1.5f};

        GitMarkerColors GIT_MARKERS;

        static Theme load();
    };
}
