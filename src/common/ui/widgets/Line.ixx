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

export module etabli.ui.line;

import etabli.context;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * A horizontal or vertical line widget.
     */
    class Line : public Widget {
    public:
        /**
         * Line orientation style.
         */
        enum LineStyle { HORIZ, VERT };

        Line(LineStyle style = HORIZ);

        /**
         * Returns the current line style.
         */
        LineStyle getLineStyle() const { return style; }

        /**
         * Sets the line orientation style.
         */
        void setLineStyle(LineStyle style);

    private:
        LineStyle style;
    };

    /**
     * A horizontal line widget.
     */
    class HLine : public Line {
    public:
        HLine() : Line(HORIZ) {}
    };

    /**
     * A vertical line widget.
     */
    class VLine : public Line {
    public:
        VLine() : Line(VERT) {}
    };
}
