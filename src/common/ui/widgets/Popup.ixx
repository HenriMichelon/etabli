export module etabli.ui.popup;

import etabli.context;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * %A widget rendered at a fixed (x, y) position relative to its parent,
     * always drawn on top of sibling widgets.
     */
    class Popup : public Widget {
    public:
        /**
         * Creates a Popup at the given position relative to its parent's origin.
         */
        Popup(
            const float x,
            const float y,
            const Type type = POPUP)
            : Widget{type},
              posX{x},
              posY{y} {
            overlap = true;
        }

        /**
         * Returns the X offset from the parent's origin.
         */
        float getX() const { return posX; }

        /**
         * Returns the Y offset from the parent's origin.
         */
        float getY() const { return posY; }

        /**
         * Resizes the popup then hangs it below its (x, y) position, flipped above it
         * when there is not enough room below.
         */
        void hangFromAnchor(
            const float width,
            const float height) {
            const auto &area = getParent()->getRect();
            const auto w = width > area.width ? area.width : width;
            const auto h = height > area.height ? area.height : height;
            setSize(w, h);
            const auto below = posY - h;
            setPos(
                keepInside(posX, area.x, area.width - w),
                keepInside(below < area.y ? posY : below, area.y, area.height - h));
        }

        void eventAttach() override {
            setPos(posX, posY);
            Widget::eventAttach();
        }

    private:
        float posX;
        float posY;

        static float keepInside(
            const float position,
            const float origin,
            const float space) {
            if (position > (origin + space)) {
                return origin + space;
            }
            return position < origin ? origin : position;
        }
    };

}