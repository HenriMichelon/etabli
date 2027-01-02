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

export module etabli.ui.slider;

import std;
import etabli.context;
import etabli.window_event;
import etabli.types;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.value_select;

export namespace etabli::ui {

    /**
     * %A value selected by dragging a grip along a track
     */
    class Slider : public ValueSelect {
    public:
        /**
         * Slider orientation.
         */
        enum Type { HORIZONTAL, VERTICAL };

        //! Default size of the grip, in square units
        static constexpr float DEFAULT_GRIP_SIZE{14.0f};
        //! Default thickness of the track, in square units
        static constexpr float DEFAULT_TRACK_SIZE{6.0f};
        //! Space kept between the grip & the two ends of the slider, half of it at each end.
        //! %A widget overflowing the rectangle of its parent is not drawn : this absorbs the
        //! rounding of the position of the grip when it reaches an end.
        static constexpr float EDGE_MARGIN{1.0f};

        /**
         * Constructor.
         * @param type Orientation (HORIZONTAL or VERTICAL).
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Amount the value is rounded to, also added or removed by the mouse wheel.
         */
        Slider(
            Type type = HORIZONTAL,
            float min = 0.0f,
            float max = 100.0f,
            float value = 0.0f,
            float step = 1.0f);

        /**
         * Returns the slider orientation
         */
        auto getSliderType() const { return type; }

        /**
         * Returns the size of the grip.
         */
        auto getGripSize() const { return gripSize; }

        /**
         * Changes the size of the grip.
         */
        void setGripSize(float size);

        /**
         * Returns the thickness of the track.
         */
        auto getTrackSize() const { return trackSize; }

        /**
         * Changes the thickness of the track.
         */
        void setTrackSize(float size);

        /**
         * Returns the widget drawn behind the grip.
         */
        auto getTrack() const { return track; }

        /**
         * Returns the widget drawn over the track.
         */
        auto getFill() const { return fill; }

        /**
         * Returns the widget the user drags to change the value
         */
        auto getGrip() const { return grip; }

        /**
         * Sets the UI resources of the widgets created by the slider.
         * @param resTrack Resource for the track.
         * @param resFill Resource for the part of the track before the grip.
         * @param resGrip Resource for the grip.
         */
        void setResources(
            const std::string &resTrack,
            const std::string &resFill,
            const std::string &resGrip);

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

    protected:
        /**
         * Constructor for a derived slider drawn with its own widget type & its own parts.
         * @param widgetType Type of the derived widget.
         * @param type Orientation (HORIZONTAL or VERTICAL).
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Amount the value is rounded to.
         */
        Slider(
            Widget::Type widgetType,
            Type type,
            float min,
            float max,
            float value,
            float step);

        std::shared_ptr<Widget> track;
        std::shared_ptr<Widget> fill;
        std::shared_ptr<Widget> grip;

        void eventRangeChange() override;

        //! Places the track, the fill & the grip for the current value & size
        virtual void update();

        //! Returns the distance the start of the grip travels along the axis of the slider
        static float travel(
            float length,
            float gripLength);

    private:
        const Type type;
        bool dragging{false};
        float gripSize{DEFAULT_GRIP_SIZE};
        float trackSize{DEFAULT_TRACK_SIZE};

        void setValueAt(
            float x,
            float y);

        bool scrollWithWheel(
            float x,
            float y,
            float notches);
    };

    /**
     * %A horizontal Slider
     */
    class HSlider : public Slider {
    public:
        /**
         * Constructor.
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Amount the value is rounded to.
         */
        HSlider(
            const float min = 0.0f,
            const float max = 100.0f,
            const float value = 0.0f,
            const float step = 1.0f)
            : Slider{
                  HORIZONTAL,
                  min,
                  max,
                  value,
                  step} {}
    };

    /**
     * %A vertical Slider
     */
    class VSlider : public Slider {
    public:
        /**
         * Constructor.
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Amount the value is rounded to.
         */
        VSlider(
            const float min = 0.0f,
            const float max = 100.0f,
            const float value = 0.0f,
            const float step = 1.0f)
            : Slider{
                  VERTICAL,
                  min,
                  max,
                  value,
                  step} {}
    };

}
