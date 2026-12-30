export module etabli.ui.image_selection;

import std;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.resources.image;
import etabli.types;
import etabli.ui.core;
import etabli.ui.image;
import etabli.ui.uiresource;
import etabli.window_event;

export namespace etabli::ui {
    class ImageSelection : public Image {
    public:
        inline static constexpr Event<Rect> SELECTED{};

        ImageSelection(
            const etabli::Image &image,
            Color outline,
            std::optional<std::vector<Rect>> targets);

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;
        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;
        bool eventMouseMove(
            uint32 buttons,
            float x,
            float y) override;
        void eventMouseLeave() override;
        void draw(
            UIResource &resources,
            Vector2DRenderer &renderer,
            bool stage) const override;

    private:
        Color outline;
        std::optional<std::vector<Rect>> targets;
        std::optional<Point2D> dragStart;
        std::optional<Rect> selection;
        bool pressed{};

        Point2D imagePosition(
            float x,
            float y) const;
        void updateSelection(
            float x,
            float y);
    };
}
