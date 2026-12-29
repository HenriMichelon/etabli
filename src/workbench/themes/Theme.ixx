export module etabli.workbench.theme;

import std;
import etabli.geometry_2d;
import etabli.ui.core;

export namespace etabli::workbench::theme {
    inline constexpr float DESKTOP_PADDING{12.0f};
    inline constexpr float TITLE_BAR_PADDING{5.0f};
    inline constexpr float ICON_PADDING{4.0f};
    inline constexpr float TITLE_BAR_HEIGHT{34.0f};
    inline constexpr float STATUS_BAR_HEIGHT{30.0f};
    inline constexpr float CATEGORY_BORDER{6.0f};
    inline constexpr float CATEGORY_MIN_WIDTH{185.0f};
    inline constexpr float CATEGORY_MIN_HEIGHT{176.0f};
    inline constexpr float CATEGORY_SCROLL_WIDTH{18.0f};
    inline constexpr float CATEGORY_ROW_HEIGHT{96.0f};
    inline constexpr float CATEGORY_CASCADE_OFFSET{26.0f};
    inline constexpr float ICON_WIDTH{138.0f};
    inline constexpr Rect CATEGORY_INITIAL_RECT{76.0f, 260.0f, 410.0f, 360.0f};
    inline constexpr Color CATEGORY_TITLE_ACTIVE{0.96f, 0.96f, 0.91f, 1.0f};
    inline constexpr Color CATEGORY_TITLE_INACTIVE{0.55f, 0.65f, 0.76f, 1.0f};
    inline constexpr std::string_view CATEGORY_FRAME_RESOURCE{"style=RAISED;color=0.055,0.13,0.23,1"};
    inline const std::string TITLE_BAR_RESOURCE = std::format(
        "height={};style=RAISED;color=0.105,0.28,0.49,1", TITLE_BAR_HEIGHT);
    inline const std::string STATUS_BAR_RESOURCE = std::format("height={};style=FLAT", STATUS_BAR_HEIGHT);
    inline constexpr std::string_view QUIT_BUTTON_RESOURCE{"width=25;height=25"};
    inline constexpr std::string_view QUIT_ICON_RESOURCE{"width=14;height=14"};
    inline const std::string DESKTOP_ICON_RESOURCE = std::format(
        "width={};height=92;style=FLAT;color=0.105,0.28,0.49,1", ICON_WIDTH);
    inline constexpr std::string_view GLYPH_RESOURCE{"width=54;height=54"};
    inline constexpr std::array DESKTOP_COLOR{0.036f, 0.091f, 0.18f, 1.0f};

    inline std::shared_ptr<ui::Style> createStyle() {
        auto style = ui::Style::create("3D");
        style->setOption("color_text", "0.96,0.96,0.91,1");
        style->setOption("color_button", "0.36,0.19,0.075,1");
        style->setOption("color_shadow_dark", "0.014,0.033,0.072,1");
        style->setOption("color_shadow_bright", "0.64,0.76,0.87,1");
        return style;
    }
}
