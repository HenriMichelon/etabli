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

export module etabli.ui.modal_dialog;

import std;

import etabli.geometry_2d;
import etabli.ui.core;
import etabli.ui.dialog_box;
import etabli.ui.dialog_button;

export namespace etabli::ui {

    /**
     * %A DialogBox displayed in its own modal Window centered on the screen.
     */
    class ModalDialog : public Window {
    public:
        /**
         * Creates a dialog centered on the screen, displayed by open().
         * @param title Text displayed at the top of the dialog.
         * @param buttons Labels of the buttons, displayed left to right.
         * @param width Width of the dialog, in screen units.
         * @param height Height of the dialog, in screen units.
         * @param resource Resource string for the box drawn around the dialog.
         */
        ModalDialog(
            const std::string &title,
            const std::vector<std::string> &buttons = {},
            float width = DialogBox::DEFAULT_WIDTH,
            float height = DialogBox::DEFAULT_HEIGHT,
            const std::string &resource = "");

        /**
         * Attach the dialog (a parent is needed to find the current NativeWindow)
         */
        void add(const Window &parent);

        /**
         * Attach the dialog (a parent is needed to find the current NativeWindow)
         */
        void add(const Widget &parent);

        /**
         * Returns the dialog box displayed by the popup.
         */
        DialogBox &getDialog() const;

        /** Sets generic button contents before this dialog is attached. */
        void setButtons(const std::vector<DialogButton> &buttons);

        /**
         * Changes the size of the buttons.
         */
        void setButtonSize(
            const float width,
            const float height) {
            buttonWidth = width;
            buttonHeight = height;
        }

        /**
         * Overrides the title-bar X visibility from the dialog_close_button_visible style option.
         * The button is hidden when neither the option nor an explicit override enables it.
         */
        void setCloseButtonVisible(bool visible);

        bool isCloseButtonVisible() const { return closeButtonVisible; }

        void _eventAttach() override;

    private:
        std::vector<DialogButton> buttonContents;
        const std::string title;
        const std::string resource;
        float buttonWidth{DialogBox::DEFAULT_BUTTON_WIDTH};
        float buttonHeight{DialogBox::DEFAULT_BUTTON_HEIGHT};
        bool closeButtonVisible{false};
        bool closeButtonVisibilityOverridden{false};
        std::shared_ptr<DialogBox> dialog;

        static Rect centered(
            float width,
            float height);
    };

}
