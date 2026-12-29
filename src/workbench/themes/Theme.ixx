export module etabli.workbench.theme;

import std;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.ui.floating_window;

export namespace etabli::workbench::theme {
    inline constexpr float DESKTOP_PADDING{12.0f};
    inline constexpr float STATUS_BAR_PADDING{4.0f};
    inline constexpr float ICON_PADDING{4.0f};
    inline constexpr float CATEGORY_TITLE_HEIGHT{25.0f};
    inline constexpr float STATUS_BAR_HEIGHT{30.0f};
    inline constexpr float CATEGORY_TITLE_PADDING{2.0f};
    inline constexpr float CATEGORY_RESIZE_EDGE{6.0f};
    inline constexpr float CATEGORY_MIN_WIDTH{185.0f};
    inline constexpr float CATEGORY_MIN_HEIGHT{176.0f};
    inline constexpr float CATEGORY_SCROLL_WIDTH{18.0f};
    inline constexpr float CATEGORY_ROW_HEIGHT{96.0f};
    inline constexpr float CATEGORY_CASCADE_OFFSET{26.0f};
    inline constexpr float ICON_WIDTH{138.0f};
    inline constexpr Rect CATEGORY_INITIAL_RECT{76.0f, 260.0f, 410.0f, 360.0f};
    inline constexpr std::string_view QUIT_BUTTON_RESOURCE{"width=20;height=20"};
    inline constexpr std::string_view QUIT_ICON_RESOURCE{"width=12;height=12"};
    inline constexpr std::string_view CATEGORY_CLOSE_RESOURCE{"width=16;height=16"};
    inline constexpr std::string_view CATEGORY_CLOSE_ICON_RESOURCE{"width=9;height=9"};
    inline const std::string CATEGORY_SCROLL_RAIL_RESOURCE = std::format("width={}", CATEGORY_SCROLL_WIDTH);
    inline constexpr std::string_view CATEGORY_SCROLL_TRACK_RESOURCE{"style=LOWERED"};
    inline constexpr std::string_view CATEGORY_SCROLL_THUMB_RESOURCE{"style=RAISED"};
    inline const std::string CATEGORY_RESIZE_RESOURCE = std::format("height={};style=RAISED", CATEGORY_SCROLL_WIDTH);
    inline constexpr std::string_view CATEGORY_RESIZE_ICON_RESOURCE{"width=10;height=10"};
    inline constexpr std::string_view CATEGORY_RESIZE_SVG{R"svg(
<svg xmlns="http://www.w3.org/2000/svg" width="12" height="12" viewBox="0 0 12 12">
    <path d="M1 10L10 1V3L3 10ZM5 10L10 5V7L7 10Z"/>
</svg>)svg"};
    inline constexpr std::string_view GLYPH_RESOURCE{"width=54;height=54"};

    class Theme {
    public:
        Theme(const std::filesystem::path &path);

        const std::optional<Color> &getDesktopBackground() const { return desktopBackground; }

        std::shared_ptr<ui::Style> createStyle() const;
        std::string getStatusBarResource() const;
        std::string getDesktopIconResource() const;
        ui::FloatingWindowStyle createCategoryWindowStyle(const std::filesystem::path &iconDirectory) const;

    private:
        std::string styleName{"3D"};
        std::map<std::string, Color> styleColors;
        std::optional<Color> desktopBackground;
        std::optional<Color> statusBarBackground;
        std::optional<Color> categoryFrameBackground;
        std::optional<Color> categoryTitleBackground;
        std::optional<Color> iconSelection;
        std::optional<Color> inactiveTitleText;
    };
}
