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

export module etabli.ui.color_slider;

import std;
import etabli.context;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.arrow;
import etabli.ui.slider;

export namespace etabli::ui {

    /**
     * %A Slider selecting a value along a gradient of colors, with a solid arrow as a grip
     */
    class ColorSlider : public Slider {
    public:
        //! Number of strips the gradient is drawn with
        static constexpr uint32 DEFAULT_STEPS{64};
        //! Default size of the arrow, in square units
        static constexpr float DEFAULT_ARROW_SIZE{10.0f};

        /**
         * Constructor.
         * @param type Orientation (HORIZONTAL or VERTICAL).
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Amount the value is rounded to, also added or removed by the mouse wheel.
         */
        ColorSlider(
            Type type = HORIZONTAL,
            float min = 0.0f,
            float max = 100.0f,
            float value = 0.0f,
            float step = 1.0f);

        /**
         * Returns the colors the gradient is interpolated between, evenly spaced
         */
        const auto &getColors() const { return colors; }

        /**
         * Changes the colors the gradient is interpolated between, evenly spaced.
         * The first one is displayed at the minimum value, the last one at the maximum.
         */
        void setColors(const std::vector<Color> &colors);

        /**
         * Returns the color of the gradient at a given position, in [0.0, 1.0]
         */
        Color colorAt(float ratio) const;

        /**
         * Returns the rectangle the gradient is drawn in, next to the arrow
         */
        const auto &getTrackRect() const { return trackRect; }

        /**
         * Returns the number of strips the gradient is drawn with
         */
        auto getSteps() const { return steps; }

        /**
         * Changes the number of strips the gradient is drawn with
         */
        void setSteps(uint32 steps);

        /**
         * Returns the arrow the user drags to change the value
         */
        auto getArrow() const { return arrow; }

        /**
         * Sets the UI resources of the widgets created by the slider, hiding the three
         * resources of a Slider : the gradient replaces the track & the fill.
         * @param resArrow Resource for the arrow.
         */
        void setResources(const std::string &resArrow);

    protected:
        void update() override;

    private:
        std::vector<Color> colors;
        uint32 steps{DEFAULT_STEPS};
        Rect trackRect{};
        std::shared_ptr<Arrow> arrow;
    };

    /**
     * %A horizontal ColorSlider
     */
    class HColorSlider : public ColorSlider {
    public:
        HColorSlider(
            const float min = 0.0f,
            const float max = 100.0f,
            const float value = 0.0f,
            const float step = 1.0f)
            : ColorSlider{
                  HORIZONTAL,
                  min,
                  max,
                  value,
                  step} {}
    };

    /**
     * %A vertical ColorSlider
     */
    class VColorSlider : public ColorSlider {
    public:
        VColorSlider(
            const float min = 0.0f,
            const float max = 100.0f,
            const float value = 0.0f,
            const float step = 1.0f)
            : ColorSlider{
                  VERTICAL,
                  min,
                  max,
                  value,
                  step} {}
    };

}
