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

export module etabli.ui.spin_buttons;

import std;
import etabli.context;
import etabli.types;
import etabli.ui.arrow;
import etabli.ui.button;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * %A pair of two buttons, one incrementing and one decrementing a value.
     */
    class SpinButtons : public Widget {
    public:
        /**
         * Placement of the two buttons.
         */
        enum Orientation {
            //! The incrementing button is above the decrementing one
            VERTICAL,
            //! The incrementing button is at the right of the decrementing one
            HORIZONTAL,
        };

        //! Default width of the column of the two buttons
        static constexpr float DEFAULT_WIDTH{16.0f};
        //! Default delay in milliseconds before the first repetition of a button held down
        static constexpr uint32 DEFAULT_REPEAT_DELAY{400};
        //! Default delay in milliseconds between two repetitions of a button held down
        static constexpr uint32 DEFAULT_REPEAT_INTERVAL{60};

        /**
         * Creates a pair of two buttons.
         */
        SpinButtons(Orientation orientation = VERTICAL);

        /**
         * Returns the placement of the two buttons
         */
        auto getOrientation() const { return orientation; }

        /**
         * Changes the placement of the two buttons
         */
        void setOrientation(Orientation orientation);

        /**
         * Returns the delay in milliseconds before the first repetition of a button held down
         */
        auto getRepeatDelay() const { return repeatDelay; }

        /**
         * Changes the delay in milliseconds before the first repetition of a button held down
         */
        void setRepeatDelay(const uint32 milliseconds) { repeatDelay = milliseconds; }

        /**
         * Returns the delay in milliseconds between two repetitions of a button held down
         */
        auto getRepeatInterval() const { return repeatInterval; }

        /**
         * Changes the delay in milliseconds between two repetitions of a button held down,
         * zero to only send a signal on each click
         */
        void setRepeatInterval(const uint32 milliseconds) { repeatInterval = milliseconds; }

        /**
         * Returns the button incrementing the value
         */
        auto getUpButton() const { return upButton; }

        /**
         * Returns the button decrementing the value
         */
        auto getDownButton() const { return downButton; }

        /**
         * Sets the UI resources of the widgets created by the pair of buttons.
         * @param resButton Resource for the two buttons.
         * @param resArrow Resource for the arrows of the two buttons.
         */
        void setResources(
            const std::string &resButton,
            const std::string &resArrow);

    protected:
        void eventResize() override;

    private:
        Orientation orientation;
        uint32 repeatDelay{DEFAULT_REPEAT_DELAY};
        uint32 repeatInterval{DEFAULT_REPEAT_INTERVAL};
        bool repeating{false};
        bool repeated{false};
        std::chrono::steady_clock::time_point nextRepeat;
        std::shared_ptr<Button> upButton;
        std::shared_ptr<Button> downButton;
        std::shared_ptr<Arrow> upArrow;
        std::shared_ptr<Arrow> downArrow;

        void updateButtonsSize() const;

        void step(float steps) const;

        void onClick(float steps);

        void onProcess();
    };

}
