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

export module etabli.ui.knob;

import std;
import etabli.context;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.resources.font;
import etabli.types;
import etabli.ui.core;
import etabli.ui.value_select;

export namespace etabli::ui {

    /**
     * %A value selected by rotating a disc.
     */
    class Knob : public ValueSelect {
    public:
        //! Default angle of the minimum value in degrees counterclockwise from the horizontal axis
        static constexpr float DEFAULT_START_ANGLE{225.0f};
        //! Default angle swept clockwise from the minimum to the maximum value in degrees
        static constexpr float DEFAULT_SWEEP_ANGLE{270.0f};
        //! Default number of intervals between the graduations drawn around the disc
        static constexpr uint32 DEFAULT_DIVISIONS{8};
        //! Default length of the graduations
        static constexpr float DEFAULT_TICK_LENGTH{4.0f};
        //! Default thickness of the graduations
        static constexpr float DEFAULT_TICK_WIDTH{1.0f};
        //! Default space kept between the disc and the graduations
        static constexpr float DEFAULT_TICK_GAP{2.0f};
        //! Default space kept between the graduations and the labels
        static constexpr float DEFAULT_LABEL_GAP{2.0f};
        //! Default thickness of the cursor drawn inside the disc
        static constexpr float DEFAULT_CURSOR_WIDTH{2.0f};
        //! Default distance between the center of the disc and the start of the cursor
        static constexpr float DEFAULT_CURSOR_START{0.35f};
        //! Default distance between the center of the disc and the end of the cursor
        static constexpr float DEFAULT_CURSOR_END{0.85f};

        /**
         * Creates a knob.
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Wheel mouse step.
         */
        Knob(
            float min = 0.0f,
            float max = 100.0f,
            float value = 0.0f,
            float step = 1.0f);

        /**
         * Returns the angle of the minimum value in degrees counterclockwise from the horizontal axis
         */
        auto getStartAngle() const { return startAngle; }

        /**
         * Changes the angle of the minimum value in degrees counterclockwise from the horizontal axis
         */
        void setStartAngle(float degrees);

        /**
         * Returns the angle swept clockwise from the minimum to the maximum value in degrees
         */
        auto getSweepAngle() const { return sweepAngle; }

        /**
         * Changes the angle swept clockwise from the minimum to the maximum value in degrees
         */
        void setSweepAngle(float degrees);

        /**
         * Returns the number of intervals between the graduations drawn around the disc
         */
        auto getDivisions() const { return divisions; }

        /**
         * Changes the number of intervals between the graduations drawn around the disc
         */
        void setDivisions(uint32 divisions);

        /**
         * Returns true if the graduations are drawn around the disc
         */
        auto areTicksVisible() const { return ticksVisible; }

        /**
         * Shows or hides the graduations drawn around the disc
         */
        void setTicksVisible(bool visible = true);

        /**
         * Returns true if the value of each graduation is drawn around the disc
         */
        auto areLabelsVisible() const { return labelsVisible; }

        /**
         * Shows or hides the value of each graduation
         */
        void setLabelsVisible(bool visible = true);

        /**
         * Returns the number of decimals of the labels
         */
        auto getPrecision() const { return precision; }

        /**
         * Changes the number of decimals of the labels
         */
        void setPrecision(uint32 precision);

        /**
         * Returns the length of the graduations.
         */
        auto getTickLength() const { return tickLength; }

        /**
         * Changes the length of the graduations.
         */
        void setTickLength(float length);

        /**
         * Returns the thickness of the graduations.
         */
        auto getTickWidth() const { return tickWidth; }

        /**
         * Changes the thickness of the graduations.
         */
        void setTickWidth(float width);

        /**
         * Returns the space kept between the disc & the graduations.
         */
        auto getTickGap() const { return tickGap; }

        /**
         * Changes the space kept between the disc & the graduations.
         */
        void setTickGap(float gap);

        /**
         * Returns the space kept between the graduations & the labels.
         */
        auto getLabelGap() const { return labelGap; }

        /**
         * Changes the space kept between the graduations & the labels.
         */
        void setLabelGap(float gap);

        /**
         * Returns the thickness of the cursor drawn inside the disc.
         */
        auto getCursorWidth() const { return cursorWidth; }

        /**
         * Changes the thickness of the cursor drawn inside the disc.
         */
        void setCursorWidth(float width);

        /**
         * Returns the distance between the center of the disc and the start of the cursor
         */
        auto getCursorStart() const { return cursorStart; }

        /**
         * Returns the distance between the center of the disc and the end of the cursor
         */
        auto getCursorEnd() const { return cursorEnd; }

        /**
         * Changes the extent of the cursor drawn inside the disc.
         * @param start Distance between the center and the start of the cursor
         * @param end Distance between the center and the end of the cursor
         */
        void setCursorExtent(
            float start,
            float end);

        /**
         * Returns the center of the disc
         */
        Point2D getCenter() const;

        /**
         * Returns the radius of the disc.
         */
        float getRadius() const;

        /**
         * Returns the distance between the center of the disc and the start of the graduations
         */
        float getTicksRadius() const;

        /**
         * Returns the distance between the center of the disc and the center of the labels.
         */
        float getLabelsRadius() const;

        /**
         * Returns the height of a label
         */
        float getLabelHeight() const;

        /**
         * Returns the width of the widest label
         */
        float getMaxLabelWidth() const;

        /**
         * Returns the angle of a value in radians counterclockwise from the horizontal axis
         */
        float angleOf(float value) const;

        /**
         * Returns the point at a given angle and a given distance from the center of the disc.
         * @param angle Angle in radians
         * @param distance Distance from the center
         */
        Point2D pointAt(
            float angle,
            float distance) const;

        /**
         * Returns the value of a graduation
         */
        float valueOfTick(uint32 index) const;

        /**
         * Returns the label of a graduation
         */
        std::string labelOfTick(uint32 index) const;

    protected:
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
        float startAngle{DEFAULT_START_ANGLE};
        float sweepAngle{DEFAULT_SWEEP_ANGLE};
        uint32 divisions{DEFAULT_DIVISIONS};
        uint32 precision{0};
        bool ticksVisible{true};
        bool labelsVisible{false};
        float tickLength{DEFAULT_TICK_LENGTH};
        float tickWidth{DEFAULT_TICK_WIDTH};
        float tickGap{DEFAULT_TICK_GAP};
        float labelGap{DEFAULT_LABEL_GAP};
        float cursorWidth{DEFAULT_CURSOR_WIDTH};
        float cursorStart{DEFAULT_CURSOR_START};
        float cursorEnd{DEFAULT_CURSOR_END};
        bool dragging{false};
        bool inGap{false};
        mutable float labelWidth{0.0f};
        mutable float labelHeight{0.0f};
        mutable const Font *measuredFont{nullptr};
        mutable float measuredScale{0.0f};
        mutable float measuredMin{0.0f};
        mutable float measuredMax{0.0f};
        mutable uint32 measuredDivisions{0};
        mutable uint32 measuredPrecision{0};

        void measureLabels() const;

        float getTicksBand() const;

        float getLabelsOffset() const;

        float getBandWidth() const;

        float getBandHeight() const;

        void setValueAt(
            float x,
            float y);

        bool scrollWithWheel(
            float x,
            float y,
            float notches);
    };
}
