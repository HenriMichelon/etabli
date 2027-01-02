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

export module etabli.ui.color_wheel;

import std;
import etabli.context;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * %A disc selecting the hue & the saturation of a color
     */
    class ColorWheel : public Widget {
    public:
        //! Number of angular subdivisions the disc is drawn with
        static constexpr uint32 DEFAULT_SEGMENTS{360};
        //! Number of concentric rings the disc is drawn with : narrow rings keep the round
        //! caps of the arcs small, which is what makes them tile the disc cleanly
        static constexpr uint32 DEFAULT_RINGS{48};
        //! Default radius of the circle displaying the selected hue & saturation
        static constexpr float DEFAULT_CURSOR_RADIUS{4.0f};
        //! Default width of the border of the circle displaying the selection
        static constexpr float DEFAULT_CURSOR_BORDER{1.5f};

        /**
         * Converts the selected color into the color the disc is drawn with, used when the
         * colors of the UI are not in the same space as the selected color.
         */
        using Transform = std::function<Color(const Color &)>;

        /**
         * Creates a color wheel.
         * @param hue Initial hue, in [0.0, 1.0].
         * @param saturation Initial saturation, in [0.0, 1.0].
         * @param brightness Brightness the disc is drawn with, in [0.0, 1.0].
         */
        ColorWheel(
            float hue = 0.0f,
            float saturation = 0.0f,
            float brightness = 1.0f);

        /**
         * Returns the selected hue in [0.0, 1.0]
         */
        auto getHue() const { return hue; }

        /**
         * Returns the selected saturation in [0.0, 1.0]
         */
        auto getSaturation() const { return saturation; }

        /**
         * Returns the brightness the disc is drawn with in [0.0, 1.0]
         */
        auto getBrightness() const { return brightness; }

        /**
         * Returns the alpha of the selected color in [0.0, 1.0]
         */
        auto getAlpha() const { return alpha; }

        /**
         * Moves the cursor, pushing an UIEvent::OnColorChange event if the color changes
         */
        void setHueSaturation(
            float hue,
            float saturation);

        /**
         * Changes the brightness the disc is drawn with
         */
        void setBrightness(float brightness);

        /**
         * Changes the alpha of the selected color
         */
        void setAlpha(float alpha);

        /**
         * Returns the selected color
         */
        Color getColor() const;

        /**
         * Moves the cursor & changes the brightness to display a color
         */
        void setColor(const Color &color);

        /**
         * Returns the color the disc is drawn with at a given hue & saturation with the preview
         * transform applied
         */
        Color displayedColorAt(
            float hue,
            float saturation) const;

        /**
         * Sets the conversion applied to the colors before drawing the disc
         */
        void setPreviewTransform(const Transform &transform);

        /**
         * Returns the center of the disc, in screen units
         */
        Point2D getCenter() const;

        /**
         * Returns the radius of the disc, in vertical units
         */
        float getRadius() const;

        /**
         * Returns the number of angular subdivisions the disc is drawn with
         */
        auto getSegments() const { return segments; }

        /**
         * Changes the number of angular subdivisions the disc is drawn with
         */
        void setSegments(uint32 segments);

        /**
         * Returns the number of concentric rings the disc is drawn with
         */
        auto getRings() const { return rings; }

        /**
         * Changes the number of concentric rings the disc is drawn with
         */
        void setRings(uint32 rings);

        /**
         * Returns the radius of the circle displaying the selected hue & saturation
         */
        auto getCursorRadius() const { return cursorRadius; }

        /**
         * Changes the radius of the circle displaying the selected hue & saturation
         */
        void setCursorRadius(float radius);

        /**
         * Returns the width of the border of the circle displaying the selection
         */
        auto getCursorBorder() const { return cursorBorder; }

        /**
         * Changes the width of the border of the circle displaying the selection
         */
        void setCursorBorder(float width);

        /**
         * Converts a HSV color to RGBA
         */
        static Color fromHSV(
            float hue,
            float saturation,
            float brightness,
            float alpha = 1.0f);

        /**
         * Converts a RGBA color to HSV, the alpha is dropped
         */
        struct Hsv {
            float hue, saturation, brightness;
        };

        static Hsv toHSV(const Color &color);

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override;

    private:
        float hue;
        float saturation;
        float brightness;
        float alpha{1.0f};
        uint32 segments{DEFAULT_SEGMENTS};
        uint32 rings{DEFAULT_RINGS};
        float cursorRadius{DEFAULT_CURSOR_RADIUS};
        float cursorBorder{DEFAULT_CURSOR_BORDER};
        bool dragging{false};
        Transform previewTransform;

        void selectAt(
            float x,
            float y);

        void notifyColorChange(const Color &previous);
    };

}
