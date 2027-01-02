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

export module etabli.ui.color_picker_button;

import std;
import etabli.context;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.button;
import etabli.ui.color_modal_dialog;
import etabli.ui.color_selector;
import etabli.ui.core;
import etabli.ui.text;

export namespace etabli::ui {

    /**
     * %A button displaying a color opening a ColorModalDialog to change it and followed by a label
     */
    class ColorPickerButton : public Widget {
    public:
        //! Default width of the button displaying the color, in square units
        static constexpr float DEFAULT_SWATCH_WIDTH{64.0f};

        //! Default title of the dialog, replaced with setDialog() for localization
        static inline const std::string DEFAULT_TITLE{"Color"};

        //! Default labels of the buttons of the dialog.
        static inline const std::vector<std::string> DEFAULT_BUTTONS{"Select", "Cancel"};

        /**
         * Parameters of the modal dialog opened when the button is clicked.
         */
        struct Dialog {
            //! Text displayed at the top of the dialog
            std::string title{DEFAULT_TITLE};
            //! Labels of the dialog buttons
            std::vector<std::string> buttons{DEFAULT_BUTTONS};
            //! Width of the dialog
            float width{ColorModalDialog::DEFAULT_WIDTH};
            //! Height of the row displaying the slider of one component
            float rowHeight{ColorPicker::DEFAULT_ROW_HEIGHT};
            //! Height reserved at the bottom of the picker for the application
            float footerHeight{0.0f};
            //! Resource string for the box drawn around the dialog
            std::string resource;
            //! Called with the dialog before it is displayed, to apply a style & a font to it
            std::function<void(ColorModalDialog &dialog)> onOpen;
        };

        /**
         * Creates a color button.
         * @param color Initial RGBA color.
         * @param label Text displayed at the right of the button.
         */
        ColorPickerButton(
            const Color &color =
                {0.0f,
                 0.0f,
                 0.0f,
                 1.0f},
            const std::string &label = "");

        /**
         * Returns the displayed color
         */
        const auto &getColor() const { return color; }

        /**
         * Changes the displayed color.
         */
        void setColor(const Color &color);

        /**
         * Returns the text displayed.
         */
        const auto &getLabel() const { return label; }

        /**
         * Changes the text displayed.
         */
        void setLabel(const std::string &label);

        /**
         * Returns the parameters of the modal dialog opened when the button is clicked
         */
        const auto &getDialog() const { return dialog; }

        /**
         * Changes the parameters of the modal dialog opened when the button is clicked
         */
        void setDialog(const Dialog &dialog) { this->dialog = dialog; }

        /**
         * Sets the conversion applied to the color before displaying it.
         */
        void setPreviewTransform(const ColorPicker::Transform &transform);

        /**
         * Returns the width of the button displaying the color.
         */
        auto getSwatchWidth() const { return swatchWidth; }

        /**
         * Changes the width of the button displaying the color.
         */
        void setSwatchWidth(float width);

        /**
         * Returns the button displaying the color
         */
        auto getButton() const { return button; }

        /**
         * Returns the text widget displaying the label
         */
        auto getLabelWidget() const { return labelText; }

        /**
         * Sets the UI resources of the widgets created by the button.
         * @param resButton Resource for the button displaying the color.
         */
        void setResources(const std::string &resButton);

    private:
        Color color;
        std::string label;
        float swatchWidth{DEFAULT_SWATCH_WIDTH};
        Dialog dialog;
        ColorPicker::Transform previewTransform;
        std::string resButton;
        std::shared_ptr<Button> button;
        std::shared_ptr<Text> labelText;

        std::string buttonResource() const;

        void applyColor() const;

        void openDialog();
    };

}
