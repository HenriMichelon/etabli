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

export module etabli.ui.value_select;

import etabli.context;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * Base class for widgets that allow selecting a numeric value within a range.
     */
    class ValueSelect : public Widget {
    public:
        /**
         * Constructor.
         * @param type The widget type.
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Step increment.
         */
        ValueSelect(
            Type type,
            float min,
            float max,
            float value,
            float step);

        /**
         * Returns the minimum value.
         */
        auto getMin() const { return min; }

        /**
         * Returns the maximum value.
         */
        auto getMax() const { return max; }

        /**
         * Returns the current value.
         */
        auto getValue() const { return value; }

        /**
         * Returns the step increment.
         */
        auto getStep() const { return step; }

        /**
         * Sets the minimum value.
         */
        virtual void setMin(float min);

        /**
         * Sets the maximum value.
         */
        virtual void setMax(float max);

        /**
         * Sets the current value.
         */
        virtual void setValue(float value);

        /**
         * Sets the step increment.
         */
        virtual void setStep(float step);

    protected:
        float min;
        float max;
        float value;
        float step;

        void eventResize() override;

        virtual void eventRangeChange();

        virtual void eventValueChange(float prev);
    };
}
