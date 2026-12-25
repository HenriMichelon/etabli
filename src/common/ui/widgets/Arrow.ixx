export module etabli.ui.arrow;

import std;
import etabli.context;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * %An arrow head
     */
    class Arrow : public Widget {
    public:
        /**
         * Direction the arrow points to.
         */
        enum Orientation {
            RIGHT = 0,
            LEFT = 1,
            UP = 2,
            DOWN = 3,
        };

        /**
         * Creates an arrow pointing to a given direction.
         * @param orientation Direction the arrow points to.
         * @param filled True to draw a solid triangle instead of an arrow head.
         */
        Arrow(
            const Orientation orientation = RIGHT,
            const bool filled = false)
            : Widget{ARROW},
              orientation{orientation},
              filled{filled} {
            drawBackground = false;
        }

        /**
         * Returns true if the arrow is drawn as a solid triangle.
         */
        auto isFilled() const { return filled; }

        /**
         * Draws the arrow as a solid triangle or as an arrow head.
         */
        void setFilled(const bool filled = true) {
            if (this->filled == filled) {
                return;
            }
            this->filled = filled;
            refresh();
        }

        /**
         * Returns the direction the arrow points to.
         */
        auto getOrientation() const { return orientation; }

        /**
         * Changes the direction the arrow points to.
         */
        void setOrientation(const Orientation orientation) {
            if (this->orientation == orientation) {
                return;
            }
            this->orientation = orientation;
            refresh();
        }

    private:
        Orientation orientation;
        bool filled;
    };

}
