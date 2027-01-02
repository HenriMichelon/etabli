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

export module etabli.ui.confirm_dialog;

import std;
import etabli.types;
import etabli.ui.core;
import etabli.ui.dialog_box;
import etabli.ui.modal_dialog;
import etabli.ui.text;

export namespace etabli::ui {

    /**
     * %A ModalDialog displaying a message to ask the user to confirm an action.
     */
    class ConfirmDialog : public ModalDialog {
    public:
        //! Receives the index of the button pressed by the user
        using Callback = std::function<void(int32 button)>;

        //! Index of the first button
        static constexpr int32 BUTTON_CONFIRM{0};

        /**
         * Creates a confirmation dialog
         * @param title Text displayed at the top of the dialog.
         * @param message Message displayed above the buttons
         * @param buttons Labels of the buttons
         * @param onClose Called with the index of the pressed button once the dialog is hidden.
         * @param width Width of the dialog
         * @param height Height of the dialog
         * @param resource Resource string for the box
         */
        ConfirmDialog(
            const std::string &title,
            const std::string &message,
            const std::vector<std::string> &buttons,
            const Callback &onClose = nullptr,
            float width = DialogBox::DEFAULT_WIDTH,
            float height = DialogBox::DEFAULT_HEIGHT,
            const std::string &resource = "");

        /**
         * Changes the message.
         */
        void setMessage(const std::string &message);

        /**
         * Returns the message.
         */
        const auto &getMessage() const { return message; }

        /**
         * Sets the function called with the index of the pressed button.
         */
        void setOnClose(const Callback &callback) { onClose = callback; }

        /**
         * Returns the index of the button that closed the dialog.
         */
        auto getSelectedButton() const { return selectedButton; }

        /**
         * Returns the widgets displaying the lines of the message.
         */
        const auto &getLines() const { return lines; }

        void _eventAttach() override;

    private:
        std::string message;
        Callback onClose;
        int32 selectedButton{DialogBox::NO_BUTTON};
        std::vector<std::shared_ptr<Text>> lines;

        void buildMessage();
    };

}
