export module etabli.workbench.theme;

import std;
import etabli.ui.core;

export namespace etabli::workbench::theme {
    inline constexpr float DESKTOP_PADDING{12.0f};
    inline constexpr float TITLE_BAR_PADDING{5.0f};
    inline constexpr float ICON_PADDING{4.0f};
    inline constexpr std::string_view TITLE_BAR_RESOURCE{"height=34;style=RAISED;color=0.105,0.28,0.49,1"};
    inline constexpr std::string_view STATUS_BAR_RESOURCE{"height=30;style=FLAT"};
    inline constexpr std::string_view QUIT_BUTTON_RESOURCE{"width=25;height=25"};
    inline constexpr std::string_view QUIT_ICON_RESOURCE{"width=14;height=14"};
    inline constexpr std::string_view DESKTOP_ICON_RESOURCE{"width=138;height=92;style=FLAT;color=0.105,0.28,0.49,1"};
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
