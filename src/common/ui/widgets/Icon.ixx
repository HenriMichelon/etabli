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

export module etabli.ui.icon;

import etabli.geometry_2d;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * Base class for the widgets displaying a small drawing fitted into their rectangle.
     */
    class Icon : public Widget {
    public:
        /**
         * Sets the color of the icon.
         */
        void setColor(const Color &color);

        /**
         * Returns the color of the icon.
         */
        auto getColor() const { return color; }

        /**
         * Returns true when a color was set with setColor().
         */
        auto hasCustomColor() const { return customColor; }

        /**
         * Restores the color given by the style.
         */
        void resetColor();

        /**
         * Sets the fraction of the widget rectangle covered by the drawing (1.0 by default).
         */
        void setScale(float scale);

        /**
         * Returns the fraction of the widget rectangle covered by the drawing.
         */
        auto getScale() const { return scale; }

        /**
         * Returns the width/height ratio of the drawing.
         */
        virtual float getSourceRatio() const = 0;

        /**
         * Returns the rectangle the drawing is fitted into.
         */
        Rect getDrawingRect(float screenRatio) const;

    protected:
        Icon(Type type);

    private:
        Color color{1.0f, 1.0f, 1.0f, 1.0f};
        bool customColor{false};
        float scale{1.0f};
    };
}
