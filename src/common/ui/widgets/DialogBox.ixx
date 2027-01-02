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

export module etabli.ui.dialog_box;

import std;
import etabli.context;

import etabli.window_event;
import etabli.types;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.dialog_button;
import etabli.ui.event;
import etabli.ui.text;

export namespace etabli::ui {

    /**
     * %A dialog box centered above its parent widget.
     */
    class DialogBox : public Widget {
    public:
        //! No button is associated with a keyboard key
        static constexpr int32 NO_BUTTON{-1};

        //! Default width of the dialog box
        static constexpr float DEFAULT_WIDTH{300.0f};
        //! Default height of the dialog box
        static constexpr float DEFAULT_HEIGHT{160.0f};
        //! Default width of the buttons
        static constexpr float DEFAULT_BUTTON_WIDTH{90.0f};
        //! Default height of the buttons
        static constexpr float DEFAULT_BUTTON_HEIGHT{30.0f};
        //! Default space between the borders of the dialog & its content
        static constexpr float DEFAULT_PADDING{4.0f};
        //! Padding between the dialog border and its title
        static constexpr float DEFAULT_TITLE_PADDING{2.0f};
        //! Default padding inside the buttons
        static constexpr float DEFAULT_BUTTON_PADDING{4.0f};

        /**
         * Creates a dialog box.
         * @param title Text displayed at the top of the dialog.
         * @param buttons Labels of the buttons, displayed left to right.
         * @param width Width of the dialog box, reduced if the parent is too small.
         * @param height Height of the dialog box, reduced if the parent is too small.
         */
        DialogBox(
            const std::string &title,
            const std::vector<std::string> &buttons = {},
            float width = DEFAULT_WIDTH,
            float height = DEFAULT_HEIGHT);

        /**
         * Returns the title displayed at the top of the dialog.
         */
        const auto &getTitle() const { return title; }

        /**
         * Changes the title displayed at the top of the dialog.
         */
        void setTitle(const std::string &title);

        /**
         * Shows or hides the title-bar X button (hidden by default).
         */
        void setCloseButtonVisible(bool visible);

        void setCloseAction(std::function<void()> action);
        void setTitleSeparatorVisible(bool visible);
        void setButtonBarVisible(bool visible);

        bool isCloseButtonVisible() const { return closeButtonVisible; }

        /**
         * Returns the text widget displaying the title.
         */
        auto getTitleWidget() const { return titleText; }

        /**
         * Returns the widget the application fills with the content of the dialog.
         */
        Widget &getContent() const;

        /**
         * Returns the button bar.
         */
        Widget &getButtonBar() const;

        /**
         * Returns the number of buttons.
         */
        int32 getCount() const { return static_cast<int32>(buttons.size()); }

        /**
         * Returns the button of a given index or `nullptr` for an invalid index.
         */
        std::shared_ptr<Button> getButton(int32 index) const;

        /** Sets the button contents before attachment. Each button needs text, an icon, or both. */
        void setButtons(const std::vector<DialogButton> &contents);

        /**
         * Sets the index of the button activated by the ENTER key or NO_BUTTON for none.
         */
        void setDefaultButton(const int32 index) { defaultButton = index; }

        /**
         * Returns the index of the button activated by the ENTER key or NO_BUTTON.
         */
        auto getDefaultButton() const { return defaultButton; }

        /**
         * Sets the index of the button activated by the ESCAPE key or NO_BUTTON for none.
         */
        void setCancelButton(const int32 index) { cancelButton = index; }

        /**
         * Returns the index of the button activated by the ESCAPE key or NO_BUTTON.
         */
        auto getCancelButton() const { return cancelButton; }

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
         * Activates a button by its index, pushing an UIEvent::OnSelectItem event.
         */
        void select(int32 index) const;

        /**
         * Sets the UI resources of the widgets created by the dialog.
         * @param resBox Resource for the box drawn around the dialog.
         * @param resSeparator Resource for the line between the title & the content.
         * @param resButton Resource for the buttons.
         */
        void setResources(
            const std::string &resBox,
            const std::string &resSeparator,
            const std::string &resButton);

        void eventAttach() override;

    private:
        struct ButtonItem {
            std::shared_ptr<Button> button;
            std::shared_ptr<Text> text;
        };

        std::vector<DialogButton> buttonContents;
        std::string title;
        float width;
        float height;
        float buttonWidth{DEFAULT_BUTTON_WIDTH};
        float buttonHeight{DEFAULT_BUTTON_HEIGHT};
        int32 defaultButton{NO_BUTTON};
        int32 cancelButton{NO_BUTTON};

        bool closeButtonVisible{false};
        std::shared_ptr<Button> closeButton;
        std::shared_ptr<Box> box;
        std::shared_ptr<Widget> titleSeparator;
        std::function<void()> closeAction;
        std::shared_ptr<Text> titleText;
        std::shared_ptr<Widget> content;
        std::shared_ptr<Widget> buttonBar;
        std::vector<ButtonItem> buttons;
    };

}
