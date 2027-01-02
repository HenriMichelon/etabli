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
