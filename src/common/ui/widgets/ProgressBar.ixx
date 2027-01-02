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

export module etabli.ui.progress_bar;

import std;
import etabli.context;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.value_select;

export namespace etabli::ui {

    /**
     * %A rectangular progress bar.
     */
    class ProgressBar : public ValueSelect {
    public:
        /**
         * Progress bar orientation.
         */
        enum Orientation {
            HORIZONTAL, //! Fills horizontally
            VERTICAL    //! Fills vertically
        };

        /**
         * Optional textual display drawn over the bar.
         */
        enum Display {
            NONE,    //! No text
            PERCENT, //! Display a percentage
            VALUE    //! Display the raw value
        };

        /**
         * Constructor.
         * @param orientation Orientation (HORIZONTAL or VERTICAL).
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Step increment.
         */
        ProgressBar(
            Orientation orientation = HORIZONTAL,
            float min = 0,
            float max = 0,
            float value = 0,
            float step = 1);

        /**
         * Returns the orientation.
         */
        auto getOrientation() const { return orientation; }

        /**
         * Sets the orientation.
         */
        void setOrientation(Orientation orientation);

        /**
         * Returns the textual display mode.
         */
        auto getDisplay() const { return display; }

        /**
         * Sets the textual display mode.
         */
        void setDisplay(Display display);

        /**
         * Sets the UI resources for the progress bar.
         */
        void setResources(const std::string &resBox);

    private:
        Display display{NONE};
        Orientation orientation;
        std::shared_ptr<Box> box;
    };

    /**
     * A vertical progress bar.
     */
    class VProgressBar : public ProgressBar {
    public:
        /**
         * Creates a vertical progress bar.
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         */
        VProgressBar(
            const float min = 0,
            const float max = 0,
            const float value = 0)
            : ProgressBar(
                  VERTICAL,
                  min,
                  max,
                  value) {}
    };

    /**
     * A horizontal progress bar.
     */
    class HProgressBar : public ProgressBar {
    public:
        /**
         * Creates a horizontal progress bar.
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         */
        HProgressBar(
            const float min = 0,
            const float max = 0,
            const float value = 0)
            : ProgressBar(
                  HORIZONTAL,
                  min,
                  max,
                  value) {}
    };

}