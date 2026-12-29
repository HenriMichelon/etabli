export module etabli.workbench.theme;

import std;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.ui.floating_window;

export namespace etabli::workbench::theme {
    struct Size {
        float width;
        float height;
    };

    struct ThemeLayout {
        float desktopPadding;
        float statusBarHeight;
        float statusBarPadding;
        Size quitButtonSize;
        Size quitIconSize;
        Size desktopIconSize;
        Size glyphSize;
        float iconPadding;
        Rect categoryInitialRect;
        Size categoryMinimumSize;
        float categoryCascadeOffset;
        float categoryFramePadding;
        float categoryTitleHeight;
        float categoryTitlePadding;
        Size categoryCloseButtonSize;
        Size categoryCloseIconSize;
        float categoryScrollWidth;
        float categoryRowHeight;
        float categoryGripHeight;
        Size categoryGripIconSize;
        float categoryResizeEdge;
    };

    struct ThemeChrome {
        std::string statusBar;
        std::string desktopIcon;
        std::string categoryFrame;
        std::string categoryTitle;
        std::string categoryScrollTrack;
        std::string categoryScrollThumb;
        std::string categoryGrip;
        std::string quitIcon;
        std::string categoryCloseIcon;
        std::string categoryGripIcon;
    };

    class Theme {
    public:
        Theme(
            const std::filesystem::path &basePath,
            const std::filesystem::path &themePath);

        const ThemeLayout &getLayout() const { return layout; }
        const std::optional<Color> &getDesktopBackground() const { return desktopBackground; }
        const std::string &getQuitIcon() const { return chrome.quitIcon; }

        std::shared_ptr<ui::Style> createStyle() const;
        std::string getStatusBarResource() const;
        std::string getQuitButtonResource() const;
        std::string getQuitIconResource() const;
        std::string getDesktopIconResource() const;
        std::string getGlyphResource() const;
        std::string getCategoryScrollTrackResource() const;
        std::string getCategoryScrollThumbResource() const;
        ui::FloatingWindowStyle createCategoryWindowStyle(const std::filesystem::path &iconDirectory) const;

    private:
        std::string styleName;
        ThemeLayout layout{};
        ThemeChrome chrome;
        std::map<std::string, Color> styleColors;
        std::optional<Color> desktopBackground;
        std::optional<Color> statusBarBackground;
        std::optional<Color> categoryFrameBackground;
        std::optional<Color> categoryTitleBackground;
        std::optional<Color> iconSelection;
        std::optional<Color> inactiveTitleText;
    };
}
