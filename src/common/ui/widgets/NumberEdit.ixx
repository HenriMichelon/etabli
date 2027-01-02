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

export module etabli.ui.number_edit;

import std;
import etabli.window_event;
import etabli.types;
export import etabli.ui.text_edit;

export namespace etabli::ui {

    /**
     * Numeric TextEdit for float and double values
     */
    class NumberEdit : public TextEdit {
    public:
        /** In integer mode, fractional input is rejected and values are displayed without decimals. */
        NumberEdit(
            double value = 0.0,
            bool integer = false);

        double getValue() const { return value; }

        float getFloatValue() const;

        void setValue(double number);

        /** Returns the significant digits used outside editing */
        uint32 getPrecision() const { return precision; }

        /** Sets significant digits in [1, double::max_digits10] without rounding the stored value. */
        void setPrecision(uint32 digits);

        /** Uses fixed decimal display outside editing, or significant digits when unset. */
        void setDecimalPlaces(std::optional<uint32> digits);

        /** Keeps the configured decimal places when formatting the value during editing. */
        void setFixedDecimalsWhileEditing(bool enabled);

        /** Applies an interactive change, clearing near-zero values in decimal display mode. */
        void setEditedValue(double number);

        /** Returns the display suffix omitted while editing. */
        const std::string &getSuffix() const { return suffix; }

        /** Sets an optional display suffix such as " m" or "°". */
        void setSuffix(const std::string &suffix);

        /** Commits valid text */
        bool commit();

        static std::optional<double> parseNumber(std::string_view text);

    protected:
        bool eventTextInput(const std::string &text) override;
        bool eventKeyDown(KeyCode key) override;
        void eventGotFocus() override;
        void eventLostFocus() override;

    private:
        double value;
        bool integer;
        uint32 precision{std::numeric_limits<double>::max_digits10};
        std::optional<uint32> decimalPlaces;
        std::string suffix;
        bool editing{false};
        bool fixedDecimalsWhileEditing{false};
        std::string formattedText;

        void updateText();
        bool acceptsInsertion(const std::string &inserted) const;
    };
}
