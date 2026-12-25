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
