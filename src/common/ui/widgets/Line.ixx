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
