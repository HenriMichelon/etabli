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

export module etabli.app.theme;

import std;
import etabli.app.session_actions;
import etabli.ui.icon_grid;
import etabli.ui.directory_views;
import etabli.ui.ruler_popup;
import etabli.ui.calendar;
import etabli.geometry_2d;
import etabli.syntax;
import etabli.resources.font;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.theme_document;
import etabli.ui.icon_theme;

export namespace etabli::theme {
    inline constexpr float DIRECTORY_DRAG_THRESHOLD = 6.0f;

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

    struct DirectoryColumnWidths {
        float type;
        float size;
        float date;
    };

    struct LockScreenLayout {
        Size size;
        float padding;
        float spacing;
        float headerHeight;
        float iconSide;
        float labelHeight;
        float fieldHeight;
        float statusHeight;
        float titleScale;
        float statusScale;
    };

    class Theme {
    public:
        static constexpr float MIN_ICON_ZOOM_PERCENT = 50.0f;
        static constexpr float MAX_ICON_ZOOM_PERCENT = 200.0f;
        static constexpr float ICON_ZOOM_STEP_PERCENT = 5.0f;

        Theme(
            std::string_view id,
            std::string_view iconThemeId = {},
            std::string_view cursorThemeId = {});
        const std::string &getId() const { return id; }
        const std::string &getIconThemeId() const { return iconThemeId; }
        const std::string &getCursorThemeId() const { return cursorThemeId; }

        const char *getSettingsIcon() const { return "etabli-settings.svg"; }
        const char *getDesktopBarSettingsIcon() const { return "etabli-desktop-bar.svg"; }
        const char *getDesktopSettingsIcon() const { return "etabli-desktop-settings.svg"; }
        const char *getHardwareSettingsIcon() const { return "etabli-hardware-settings.svg"; }
        const char *getPowerSettingsIcon() const { return "etabli-power-settings.svg"; }
        const char *getLockScreenSettingsIcon() const { return "etabli-lock-screen-settings.svg"; }
        LockScreenLayout getLockScreenLayout() const;
        std::string getLockScreenHeaderResource() const;
        std::optional<Color> getLockScreenErrorColor() const;
        ui::FloatingWindowStyle createLockScreenWindowStyle() const;
        float getIdleSettingsLabelWidth() const { return 11 * getSettingsFieldHeight(); }
        float getIdleSettingsMinimumWidth() const { return getIdleSettingsLabelWidth() + 6 * getSettingsFieldHeight(); }
        float getIdleSettingsMinimumHeight(std::size_t rows) const {
            return layout.categoryTitleHeight + (2 + rows) * getSettingsFieldHeight();
        }
        const char *getInputSettingsIcon() const { return getKeymapIcon(); }
        float getInputSettingsLabelWidth() const { return getIdleSettingsLabelWidth(); }
        float getInputSettingsMinimumWidth() const { return getIdleSettingsMinimumWidth(); }
        float getInputSettingsMinimumHeight() const { return getIdleSettingsMinimumHeight(7); }
        const char *getDisplaySettingsIcon() const { return "etabli-display-settings.svg"; }
        const char *getKeymapIcon() const { return "etabli-keyboard.svg"; }
        float getLauncherEditorLabelWidth() const { return 7 * getSettingsFieldHeight(); }
        float getLauncherEditorButtonWidth() const { return 4.5f * getSettingsFieldHeight(); }
        float getLauncherEditorMinimumHeight() const {
            return layout.categoryTitleHeight + 8 * getSettingsFieldHeight();
        }
        Rect getLauncherEditorInitialRect() const {
            auto rect = getDefaultApplicationInitialRect();
            rect.width = 24 * getSettingsFieldHeight();
            rect.height = getLauncherEditorMinimumHeight() + 2 * getFormWindowPadding();
            return rect;
        }
        float getSettingsFieldHeight() const { return layout.categoryTitleHeight; }

        float getDisplayLayoutHeight() const { return 4 * getSettingsFieldHeight(); }
        float getDisplaySettingsLabelWidth() const { return 7.5f * getSettingsFieldHeight(); }
        float getDisplaySettingsMinimumWidth() const {
            return getDisplaySettingsLabelWidth() + 6 * getSettingsFieldHeight();
        }
        float getDisplaySettingsButtonWidth() const { return 4.5f * getSettingsFieldHeight(); }
        float getDisplaySettingsMinimumHeight() const {
            return layout.categoryTitleHeight + getDisplayLayoutHeight() + 16 * getSettingsFieldHeight();
        }

        float getDesktopBarSettingsLabelWidth() const { return 5 * getSettingsFieldHeight(); }
        float getDesktopBarSettingsMinimumHeight() const {
            return layout.categoryTitleHeight + 6 * getSettingsFieldHeight();
        }
        float getSessionActionsSettingsMinimumHeight() const {
            return layout.categoryTitleHeight + (3 + sessionActionAppearance.size()) * getSettingsFieldHeight();
        }
        float getDefaultApplicationIconSize() const { return getSettingsFieldHeight() * 0.75f; }
        float getDefaultApplicationIconSpacing() const { return getSettingsFieldHeight() / 4.0f; }
        Size getDefaultApplicationMinimumSize() const {
            return {17 * getSettingsFieldHeight(), 11 * getSettingsFieldHeight()};
        }
        Rect getDefaultApplicationInitialRect() const {
            auto rect = layout.categoryInitialRect;
            rect.width = 23 * getSettingsFieldHeight();
            rect.height = 17 * getSettingsFieldHeight();
            return rect;
        }
        std::array<
            float,
            3>
        getDefaultApplicationsColumnWidths() const {
            const auto unit = getSettingsFieldHeight();
            return {9 * unit, 4 * unit, 7 * unit};
        }
        float getFormWindowPadding() const { return 0.6f * getSettingsFieldHeight(); }

        Size getAuthenticationDialogSize() const {
            return {layout.categoryMinimumSize.width + 6 * getSettingsFieldHeight(), 8 * getSettingsFieldHeight()};
        }
        float getAuthenticationButtonHorizontalPadding() const { return getFormWindowPadding(); }

        Size getLogoutDialogSize() const {
            return {layout.categoryMinimumSize.width + 5 * getSettingsFieldHeight(), 4 * getSettingsFieldHeight()};
        }
        float getLogoutActionSide() const { return 3 * getSettingsFieldHeight(); }
        float getLogoutActionIconSize() const { return 1.65f * getSettingsFieldHeight(); }
        float getLogoutActionSpacing() const { return getSettingsFieldHeight() / 6; }
        float getLogoutActionLabelScale() const { return 0.8f * getFontScale(); }
        float getDesktopSettingsMinimumHeight() const {
            return layout.categoryTitleHeight + 9 * getSettingsFieldHeight();
        }
        float getKeymapMinimumHeight() const { return layout.categoryTitleHeight + 10 * getSettingsFieldHeight(); }

        const ThemeLayout &getLayout() const { return layout; }
        const std::optional<Color> &getDesktopBackground() const { return desktopBackground; }
        const std::string &getQuitIcon() const { return chrome.quitIcon; }

        std::shared_ptr<ui::Style> createStyle() const;
        std::shared_ptr<Font> getListFont() const;
        float getFontScale() const;
        float getIconScale() const;
        float getIconStrokeWidth() const;
        std::optional<float> getFontSdfThreshold() const;
        float getFontSdfEdgeWidth() const;
        std::string getStatusBarResource() const;
        std::string getQuitButtonResource() const;
        std::string getQuitIconResource() const;
        std::string getDesktopIconResource() const;
        std::string getGlyphResource() const;
        std::string getTitleActionButtonResource() const;
        std::string getTitleActionIconResource() const;
        static constexpr float MIN_TERMINAL_ZOOM{0.5f};
        static constexpr float MAX_TERMINAL_ZOOM{2.0f};
        static constexpr float TERMINAL_ZOOM_STEP{0.05f};

        Size getTerminalWindowInitialSize() const { return {32 * getSettingsFieldHeight(), 20 * getSettingsFieldHeight()}; }
        Size getLogWindowInitialSize() const { return {28 * getSettingsFieldHeight(), 16 * getSettingsFieldHeight()}; }
        std::string_view getLogTokenColor(TokenType type) const {
            const auto background = floatingWindowBackground ? floatingWindowBackground : categoryFrameBackground;
            const auto light = background && (background->r + background->g + background->b > 1.65f);
            switch (type) {
            case TokenType::NUMBER:
            case TokenType::COMMENT:
                return light ? "#4d5361" : "#c2ccd9";
            case TokenType::TYPE:
            case TokenType::BUILTIN:
                return light ? "#00517d" : "#91d6ff";
            case TokenType::STRING:
                return light ? "#17652d" : "#a5e5ad";
            case TokenType::FUNCTION:
            case TokenType::PREPROCESSOR:
                return light ? "#653879" : "#e4c3f6";
            case TokenType::CONSTANT:
                return light ? "#784000" : "#ffd08a";
            case TokenType::ERROR:
                return light ? "#9b1c21" : "#ffb0ac";
            default:
                return {};
            }
        }
        ui::CalendarStyle getCalendarStyle() const;
        ui::RulerPopupStyle getZoomRulerPopupStyle() const;
        std::string getDirectoryToolbarResource() const;
        std::string getDirectoryButtonResource() const;
        std::string getDirectoryInputResource() const;
        std::string getDirectorySelectionResource() const;
        std::string getDirectoryAreaSelectionResource() const;
        ui::IconGridStyle createWorkbenchIconGridStyle() const;
        ui::DirectoryViewsStyle createDirectoryViewsStyle() const;
        ui::DirectoryColumnStyle createDirectoryColumnStyle() const;
        DirectoryColumnWidths getDirectoryColumnWidths() const;
        float getDirectoryMinimumWidth() const;
        ui::FloatingWindowStyle createWorkbenchWindowStyle() const;
        ui::FloatingWindowStyle createUnscrollableWorkbenchWindowStyle() const;
        const std::shared_ptr<const ui::IconTheme> &getIconTheme() const { return document.getIconTheme(); }
        std::filesystem::path iconPath(const std::filesystem::path &name) const {
            return getIconTheme()->resolve(name);
        }

    private:
        std::string id;
        std::string iconThemeId;
        std::string cursorThemeId;
        ui::ThemeDocument document;
        mutable std::shared_ptr<Font> listFont;
        ThemeLayout layout{};
        ThemeChrome chrome;
        std::optional<Color> desktopBackground;
        std::optional<Color> statusBarBackground;
        std::optional<Color> categoryFrameBackground;
        std::optional<Color> floatingWindowBackground;
        std::optional<Color> categoryTitleBackground;
        std::optional<Color> iconSelection;
        std::optional<Color> inactiveTitleText;
    };
}
