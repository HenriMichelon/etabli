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

export module etabli.ui.floating_window;

import std;
import etabli.ui.icon_theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.resources.svg;
import etabli.types;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.icon_svg;
import etabli.ui.menu;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.window_resize_bar;
import etabli.ui.window_title_bar;
import etabli.window_backend;
import etabli.window_event;

export namespace etabli::ui {
    struct FloatingWindowConfiguration {
        std::string title;
        Rect initialRect;
        Rect workspace;
        float minimumWidth{2.0f};
        float minimumHeight{2.0f};
        bool resizable{true};
        bool modal{};
    };

    struct FloatingWindowScrollStyle {
        std::string trackResource;
        std::string thumbResource;
        std::optional<float> widthPixels{};
    };

    struct FloatingWindowStyle {
        std::string frameResource;
        std::string titleResource;
        std::string closeButtonResource;
        std::string closeIconResource;
        std::string sideRailResource;
        std::string resizeBarResource;
        std::string gripResource;
        std::string gripIconResource;
        std::shared_ptr<SVG> closeIcon;
        std::shared_ptr<SVG> gripIcon;
        std::optional<Color> activeTitleColor;
        std::optional<Color> inactiveTitleColor;
        float framePadding{};
        float titlePadding{};
        float resizeEdge{};
        std::optional<FloatingWindowScrollStyle> scrollStyle;
        bool frameControlsUsePixels{};
    };

    struct FloatingWindowDrag {
        Rect initialRect;
        Point2D pointer;
        uint32 edges;
        MouseButton button;
    };

    struct FloatingWindowTitleActions {
        std::shared_ptr<const IconTheme> iconTheme;
        std::string buttonResource;
        std::string iconResource;
        std::string preferencesLabel;
        std::string zoomLabel;
        std::string showIconsLabel;
        std::string showListLabel;
        float fallbackHeight{};
        float iconScale{1.0f};
        float iconStrokeWidth{};
    };

    struct FloatingWindowViewPreferences {
        bool listView{};
        float zoom{1.0f};
        bool showHiddenFiles{};
    };

    class FloatingWindow : public Window {
    public:
        static const Event<> OnGeometryCommitted;

        FloatingWindow(
            FloatingWindowConfiguration configuration,
            FloatingWindowStyle style);

        bool isResizable() const { return configuration.resizable; }
        bool hasWindowFocus() const { return hasFocus; }
        bool isFrameOutline(const Widget &widget) const;
        bool isTitleBar(const Widget &widget) const { return titleBar.get() == &widget; }
        void setDefaultKeyboardCloseEnabled(bool enabled) { defaultKeyboardCloseEnabled = enabled; }
        void requestClose() const;
        const std::string &getTitle() const { return configuration.title; }
        void setTitle(std::string title);
        void useNativeFrame() { nativeFrame = true; }
        bool beginAltDrag(
            MouseButton button,
            float x,
            float y);

        Panel &getContent() const;
        Panel &getSideRail() const;
        const std::shared_ptr<VScrollBar> &getScrollBar() const { return scrollBar; }

        void onAttach() override;
        void onDetach() override;
        void onHide() override;
        void onGotFocus() override;
        void onLostFocus() override;
        bool onKeyDown(KeyCode key) override;
        bool onMouseDown(
            MouseButton button,
            float x,
            float y) override;

    protected:
        void onPointerMove(
            float x,
            float y) override;
        void onPointerLeave() override;
        bool usesNativeFrame() const { return nativeFrame; }
        void addTitleAction(
            const std::shared_ptr<Widget> &action,
            const std::string &resource);
        void setTitleActions(
            FloatingWindowTitleActions actions,
            bool listView,
            const std::function<void(
                WindowDecorationAction,
                const Rect &)> &onAction);
        void updateTitleActionView(bool listView);
        void openViewPreferences(
            const Rect &anchor,
            FloatingWindowViewPreferences current,
            const std::function<void(const FloatingWindowViewPreferences &)> &apply);
        void sizeTitleActionIcon(const std::shared_ptr<Widget> &icon) const;
        void setFrameSummary(const std::string &summary);

    private:
        FloatingWindowConfiguration configuration;
        FloatingWindowStyle style;
        std::shared_ptr<WindowTitleBar> titleBar;
        std::optional<FloatingWindowTitleActions> titleActions;
        std::weak_ptr<PopupMenu> viewPreferencesPopup;
        std::shared_ptr<Button> titleViewButton;
        std::shared_ptr<IconSVG> titleViewGlyph;
        bool nativeTitleActions{};
        std::shared_ptr<Box> frameOutline;
        std::shared_ptr<WindowResizeBar> resizeBar;
        std::shared_ptr<Panel> content;
        std::shared_ptr<Panel> sideRail;
        std::shared_ptr<VScrollBar> scrollBar;
        std::optional<FloatingWindowDrag> drag;
        MouseCursor resizeCursor{MouseCursor::arrow};
        bool nativeFrame{};
        bool hasFocus{false};
        bool defaultKeyboardCloseEnabled{true};

        void beginDrag(
            MouseButton button,
            float x,
            float y,
            uint32 edges);
        void finishDrag();
        void updateTitleColor();
        void setResizeCursor(MouseCursor cursor);
        MouseCursor getResizeCursor(
            float x,
            float y) const;
        uint32 getResizeEdges(
            float x,
            float y) const;
        void updateDrag(
            float x,
            float y);
    };
}
