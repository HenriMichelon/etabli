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

export module etabli.ui.spin_box;

import std;
import etabli.context;
import etabli.window_event;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.number_edit;
import etabli.ui.spin_buttons;
import etabli.ui.text_edit;
import etabli.ui.value_select;

export namespace etabli::ui {

    /**
     * %A text field displaying a numeric value with two buttons incrementing & decrementing it
     */
    class SpinBox : public ValueSelect {
    public:
        enum class NumberMode { DECIMAL, INTEGER };

        /**
         * Side of the text field where the two buttons are placed.
         */
        enum ButtonsPlacement {
            RIGHT, //! At the right of the text field (default)
            LEFT,  //! At the left of the text field
        };

        //! Default width of the column of the two buttons
        static constexpr float DEFAULT_BUTTONS_WIDTH{SpinButtons::DEFAULT_WIDTH};
        //! Default delay, in milliseconds, before the first repetition of a button held down
        static constexpr uint32 DEFAULT_REPEAT_DELAY{SpinButtons::DEFAULT_REPEAT_DELAY};
        //! Default delay, in milliseconds, between two repetitions of a button held down
        static constexpr uint32 DEFAULT_REPEAT_INTERVAL{SpinButtons::DEFAULT_REPEAT_INTERVAL};

        /**
         * Creates a spin box.
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Amount added or removed by the buttons, the arrow keys & the mouse wheel.
         */
        SpinBox(
            float min = 0.0f,
            float max = 100.0f,
            float value = 0.0f,
            float step = 1.0f);

        /** Creates a double-precision spin box. Its NumberEdit owns the value and emits OnNumberChange. */
        SpinBox(
            NumberMode mode,
            double value = 0.0);

        /** Returns the double-precision field after the widget has been styled. */
        auto getNumberEdit() const { return numberEdit; }

        /**
         * Returns the number of decimals of the displayed value
         */
        auto getPrecision() const { return precision; }

        /**
         * Changes the number of decimals of the displayed value
         */
        void setPrecision(uint32 precision);

        /** Sets fixed decimal display for the NumberEdit in decimal mode. */
        void setDecimalPlaces(std::optional<uint32> digits);

        /**
         * Returns the width of the column of the two buttons
         */
        auto getButtonsWidth() const { return buttonsWidth; }

        /**
         * Changes the width of the column of the two buttons
         */
        void setButtonsWidth(float width);

        /**
         * Returns the delay, in milliseconds, before the first repetition of a button held down
         */
        auto getRepeatDelay() const { return repeatDelay; }

        /**
         * Changes the delay, in milliseconds, before the first repetition of a button held down
         */
        void setRepeatDelay(uint32 milliseconds);

        /**
         * Returns the delay, in milliseconds, between two repetitions of a button held down
         */
        auto getRepeatInterval() const { return repeatInterval; }

        /**
         * Changes the delay, in milliseconds, between two repetitions of a button held down,
         * zero to only change the value on each click
         */
        void setRepeatInterval(uint32 milliseconds);

        /**
         * Returns true if the user can't type the value
         */
        auto isReadOnly() const { return readOnly; }

        /**
         * Allows or forbids the user to type the value
         */
        void setReadOnly(bool readOnly = true);

        /**
         * Returns the value formatted the way it is displayed
         */
        std::string getText() const;

        /**
         * Returns the editable field displaying the value
         */
        auto getTextEdit() const { return textEdit; }

        /**
         * Returns the column of the two buttons
         */
        auto getButtons() const { return buttons; }

        /**
         * Returns the side of the text field where the two buttons are placed
         */
        auto getButtonsPlacement() const { return buttonsPlacement; }

        /**
         * Changes the side of the text field where the two buttons are placed
         */
        void setButtonsPlacement(ButtonsPlacement placement);

        /**
         * Returns the button incrementing the value
         */
        std::shared_ptr<Button> getUpButton() const;

        /**
         * Returns the button decrementing the value
         */
        std::shared_ptr<Button> getDownButton() const;

        /**
         * Sets the UI resources of the widgets created by the spin box.
         * @param resTextEdit Resource for the field displaying the value.
         */
        void setResources(const std::string &resTextEdit);

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

    protected:
        void eventRangeChange() override;

    private:
        uint32 precision{0};
        ButtonsPlacement buttonsPlacement{RIGHT};
        float buttonsWidth{DEFAULT_BUTTONS_WIDTH};
        bool readOnly{false};
        uint32 repeatDelay{DEFAULT_REPEAT_DELAY};
        uint32 repeatInterval{DEFAULT_REPEAT_INTERVAL};
        std::shared_ptr<SpinButtons> buttons;
        std::shared_ptr<TextEdit> textEdit;
        std::optional<NumberMode> numberMode;
        std::optional<uint32> decimalPlaces;
        double initialNumber{};
        std::shared_ptr<NumberEdit> numberEdit;

        Alignment buttonsAlignment() const;

        std::string buttonsResource() const;

        void updateText() const;

        void commitText();

        void increment(float steps);
    };

}
