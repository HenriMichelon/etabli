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

export module etabli.ui.color_modal_dialog;

import std;
import etabli.context;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.color_selector;
import etabli.ui.modal_dialog;

export namespace etabli::ui {

    /**
     * %A ModalDialog selecting a RGBA color with a ColorPicker.
     */
    class ColorModalDialog : public ModalDialog {
    public:
        //! Called with the color selected by the user
        using ColorCallback = std::function<void(const Color &color)>;

        //! Index of the button applying the selected color
        static constexpr int32 SELECT_BUTTON{0};
        //! Index of the button closing the dialog without applying the color
        static constexpr int32 CANCEL_BUTTON{1};
        //! Default width of the dialog, narrower than a message dialog : the picker is built
        //! around a square wheel & the sliders take the width they are given
        static constexpr float DEFAULT_WIDTH{170.0f};
        //! Height reserved above & below the selector for the title & the buttons
        static constexpr float DEFAULT_DECORATION_HEIGHT{110.0f};

        /**
         * Creates a dialog selecting a color, displayed by show().
         * @param title Text displayed at the top of the dialog.
         * @param buttons Labels of the buttons, SELECT_BUTTON & CANCEL_BUTTON are their indexes.
         * @param color Color selected when the dialog opens.
         * @param onSelect Called when the user activates SELECT_BUTTON.
         * @param width Width of the dialog, in screen units.
         * @param rowHeight Height of the row displaying the slider of one component.
         * @param footerHeight Height reserved at the bottom of the picker for the application.
         * @param resource Resource string for the box drawn around the dialog, also used as
         *        the background of the selector.
         */
        ColorModalDialog(
            const std::string &title,
            const std::vector<std::string> &buttons,
            const Color &color,
            const ColorCallback &onSelect,
            float width = DEFAULT_WIDTH,
            float rowHeight = ColorPicker::DEFAULT_ROW_HEIGHT,
            float footerHeight = 0.0f,
            const std::string &resource = "");

        /**
         * Returns the color currently selected.
         */
        const Color &getColor() const;

        /**
         * Returns the selector displayed by the dialog or `nullptr` before it is displayed.
         */
        auto getColorPicker() const { return selector; }

        /**
         * Sets the conversion applied to the selected color before drawing the preview.
         */
        void setPreviewTransform(const ColorPicker::Transform &transform);

        static float dialogHeight(
            float rowHeight,
            float footerHeight = 0.0f);

        void onAttach() override;

    private:
        const Color color;
        const ColorCallback onSelect;
        const float rowHeight;
        const float footerHeight;
        const std::string resource;
        ColorPicker::Transform previewTransform;
        std::shared_ptr<ColorPicker> selector;
    };

}
