export module etabli.ui.floating_window;

import std;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.resources.svg;
import etabli.types;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.resize_grip;
import etabli.ui.scroll_bar;
import etabli.ui.text;
import etabli.window_event;

export namespace etabli::ui {
    struct FloatingWindowConfiguration {
        std::string title;
        Rect initialRect;
        Rect workspace;
        float minimumWidth{2.0f};
        float minimumHeight{2.0f};
    };

    struct FloatingWindowScrollStyle {
        std::string trackResource;
        std::string thumbResource;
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
    };

    struct FloatingWindowDrag {
        Rect initialRect;
        Point2D pointer;
        uint32 edges;
    };

    class FloatingWindow : public Window {
    public:
        static const Event<> OnGeometryCommitted;

        FloatingWindow(
            FloatingWindowConfiguration configuration,
            FloatingWindowStyle style);

        bool hasWindowFocus() const { return hasFocus; }
        bool isFrameOutline(const Widget &widget) const;
        bool isTitleBar(const Widget &widget) const { return titleBar.get() == &widget; }
        void setDefaultKeyboardCloseEnabled(bool enabled) { defaultKeyboardCloseEnabled = enabled; }
        void requestClose() const;
        const std::string &getTitle() const { return configuration.title; }
        void useNativeFrame() { nativeFrame = true; }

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

    private:
        FloatingWindowConfiguration configuration;
        FloatingWindowStyle style;
        std::shared_ptr<Box> titleBar;
        std::shared_ptr<Box> frameOutline;
        std::shared_ptr<ResizeGrip> resizeGrip;
        std::shared_ptr<Text> caption;
        std::shared_ptr<Panel> content;
        std::shared_ptr<Panel> sideRail;
        std::shared_ptr<VScrollBar> scrollBar;
        std::optional<FloatingWindowDrag> drag;
        MouseCursor resizeCursor{MouseCursor::arrow};
        bool nativeFrame{};
        bool hasFocus{false};
        bool defaultKeyboardCloseEnabled{true};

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
