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

export module etabli.ui.text_edit;

import std;
import etabli.context;

import etabli.window_event;
import etabli.types;
import etabli.ui.box;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.ui.cross_mark;
import etabli.ui.event;
import etabli.ui.text;

export namespace etabli::ui {

    /**
     * An editable single line of text widget.
     */
    class TextEdit : public Widget {
    public:
        /**
         * Creates a text edit.
         * @param text Initial text.
         * @param clearButton If true displays a cross mark to clear the text.
         */
        TextEdit(
            const std::string &text = "",
            bool clearButton = false);

        /**
         * Returns true if the clear button is enabled.
         */
        auto hasClearButton() const { return clearButton; }

        /**
         * Returns true if the widget is read-only.
         */
        auto isReadOnly() const { return readonly; }

        /**
         * Sets whether the widget is read-only.
         */
        void setReadOnly(const bool state) { readonly = state; }

        /**
         * Sets the text.
         */
        void setText(const std::string &text);
        void setPasswordMode(bool enabled);
        ~TextEdit();

        /**
         * Sets the caret position.
         */
        void setCaretPosition(uint32 start);

        /**
         * Sets the caret at the end of the text
         */
        void setCaretAtEnd();

        /**
         * Returns the text.
         */
        auto getText() const { return text; }

        /**
         * Returns the caret position.
         */
        auto getCaretPosition() const { return selStart; }

        /**
         * Returns true if a range of text is currently selected.
         */
        auto hasSelection() const { return selAnchor != selStart; }

        /**
         * Returns the index of the first selected character.
         */
        auto getSelectionStart() const { return std::min(selStart, selAnchor); }

        /**
         * Returns the index one past the last selected character.
         */
        auto getSelectionEnd() const { return std::max(selStart, selAnchor); }

        /**
         * Returns the currently selected text, or an empty string if there is no selection.
         */
        std::string getSelectedText() const;

        /**
         * Returns the index of the first displayed character.
         */
        auto getFirstDisplayedChar() const { return startPos; }

        /**
         * Returns the text currently being displayed in the text box.
         */
        auto getDisplayedText() const { return textBox->getText(); }

        /**
         * Returns the internal text widget.
         */
        auto getTextBox() const { return textBox; }

        /**
         * Sets the UI resources for the text edit.
         */
        void setResources(const std::string &resource);

        void selectAll();

        /** Returns the visual caret coordinate */
        float getCaretX() const;

        /** Returns visual selection rectangles */
        std::vector<Rect> getSelectionRects() const;

    protected:
        TextEdit(
            Type type,
            const std::string &text,
            bool clearButton);

        std::string text;
        bool readonly{false};
        bool passwordMode{};
        uint32 selStart{0};
        uint32 selAnchor{0};
        uint32 startPos{0};
        uint32 nDispChar{0};
        bool selecting{false};
        bool clearButton{false};
        std::shared_ptr<Box> box;
        std::shared_ptr<Text> textBox;
        std::shared_ptr<CrossMark> crossMark;

        bool eventKeyDown(KeyCode key) override;

        bool eventTextInput(const std::string &newText) override;

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override;

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

        void eventLostFocus() override;

        void eventResize() override;

        void computeNDispChar();

        void syncDisplay();

        float textOriginX() const;

        void moveCaretVisually(bool right);

        void insertText(const std::string &newText);

        void replaceText(
            uint32 from,
            uint32 to,
            std::string_view replacement);

        std::string displayText(
            uint32 start,
            uint32 count) const;

        void deleteSelection();

        void refreshSelection();

        uint32 characterIndexAt(float x) const;
    };
}
