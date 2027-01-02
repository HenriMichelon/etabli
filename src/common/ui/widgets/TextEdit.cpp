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

module etabli.ui.text_edit;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.resources.font;
import etabli.types;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.window_event;

namespace etabli::ui {

    TextEdit::TextEdit(
        const std::string &text,
        const bool clearButton)
        : TextEdit{
              TEXTEDIT,
              text,
              clearButton} {}

    TextEdit::TextEdit(
        const Type type,
        const std::string &text,
        const bool clearButton)
        : Widget{type},
          text(text),
          clearButton(clearButton) {
        allowFocus = true;
        consumeMouseEvent = true;
    }

    namespace {
        uint32 boundaryAt(
            const std::string &text,
            const uint32 position) {
            const auto boundaries = Font::textBoundaries(text);
            const auto i = std::ranges::upper_bound(boundaries, position);
            return i == boundaries.begin() ? 0 : *std::prev(i);
        }
        uint32 previousBoundary(
            const std::string &text,
            const uint32 position) {
            const auto boundaries = Font::textBoundaries(text);
            const auto i = std::ranges::lower_bound(boundaries, position);
            return i == boundaries.begin() ? 0 : *std::prev(i);
        }
        uint32 wordBoundary(
            const std::string &text,
            const uint32 position,
            const bool forward) {
            const auto boundaries = Font::textBoundaries(text);
            auto i = std::ranges::lower_bound(boundaries, position);
            const auto isWord = [&](const uint32 index) {
                const auto c = static_cast<unsigned char>(text[index]);
                return c >= 0x80 || c == '_' || std::isalnum(c) != 0;
            };
            if (forward) {
                while (i != boundaries.end() && *i < text.size() && !isWord(*i)) {
                    ++i;
                }
                while (i != boundaries.end() && *i < text.size() && isWord(*i)) {
                    ++i;
                }
                return i == boundaries.end() ? static_cast<uint32>(text.size()) : *i;
            }
            while (i != boundaries.begin() && !isWord(*std::prev(i))) {
                --i;
            }
            while (i != boundaries.begin() && isWord(*std::prev(i))) {
                --i;
            }
            return i == boundaries.end() ? 0 : *i;
        }
        void eraseContents(std::string &value) {
            volatile char *bytes = value.data();
            for (std::size_t index = 0; index < value.size(); ++index) {
                bytes[index] = 0;
            }
        }

        uint32 nextBoundary(
            const std::string &text,
            const uint32 position) {
            const auto boundaries = Font::textBoundaries(text);
            const auto i = std::ranges::upper_bound(boundaries, position);
            return i == boundaries.end() ? static_cast<uint32>(text.size()) : *i;
        }
    }

    void TextEdit::computeNDispChar() {
        if (box == nullptr || textBox == nullptr) {
            return;
        }
        startPos = boundaryAt(text, std::min(startPos, static_cast<uint32>(text.size())));
        const auto available = std::max(
            0.0f,
            box->getWidth() - box->getHBorder() * 2 - box->getPadding() * 2 -
                ((crossMark != nullptr && crossMark->isVisible()) ? crossMark->getWidth() + box->getPadding() * 2
                                                                  : 0.0f));
        nDispChar = 0;
        for (const auto end : Font::textBoundaries(text)) {
            if (end <= startPos) {
                continue;
            }
            const auto size = getFont()->getSize(
                displayText(startPos, end - startPos),
                textBox->getFontScale(),
                getEffectiveLayoutDirection());
            if (static_cast<float>(size.x) / getAspectRatio() > available) {
                break;
            }
            nDispChar = end - startPos;
        }
    }

    TextEdit::~TextEdit() {
        if (passwordMode) {
            eraseContents(text);
        }
    }

    void TextEdit::setPasswordMode(bool enabled) {
        if (passwordMode == enabled) {
            return;
        }
        setText("");
        passwordMode = enabled;
        syncDisplay();
    }

    std::string TextEdit::displayText(
        uint32 start,
        uint32 count) const {
        return passwordMode ? std::string(count, '*') : text.substr(start, count);
    }

    void TextEdit::setText(const std::string &TEXT) {
        if (text == TEXT) return;
        if (text.empty()) {
            selStart = 0;
            startPos = 0;
        }
        if (passwordMode) {
            eraseContents(text);
        }
        text = TEXT;
        if (selStart > text.size()) {
            selStart = static_cast<uint32>(text.size());
        }
        if (selAnchor > text.size()) {
            selAnchor = static_cast<uint32>(text.size());
        }
        if (crossMark != nullptr) {
            crossMark->setVisible(!text.empty());
        }
        selStart = boundaryAt(text, selStart);
        selAnchor = boundaryAt(text, selAnchor);
        if (textBox == nullptr) {
            return;
        }
        computeNDispChar();
        if (parent) {
            parent->refresh();
        }
        textBox->setText(displayText(startPos, nDispChar));
        box->refresh();
        refresh();
        if (!passwordMode) {
            ctx().events.push(UIEvent::OnTextChange, {text}, id);
        }
    }

    void TextEdit::selectAll() {
        selStart = 0;
        selAnchor = text.size();
        refreshSelection();
    }

    void TextEdit::refreshSelection() {
        if (textBox != nullptr) {
            textBox->refresh();
        }
        refresh();
    }

    void TextEdit::setCaretPosition(const uint32 start) {
        selStart = boundaryAt(text, std::min(start, static_cast<uint32>(text.size())));
        selAnchor = selStart;
        if (startPos > selStart) {
            startPos = selStart;
        }
        if (textBox != nullptr) {
            syncDisplay();
        }
    }

    void TextEdit::setCaretAtEnd() { setCaretPosition(text.size()); }

    std::string TextEdit::getSelectedText() const {
        if (passwordMode || !hasSelection()) {
            return "";
        }
        const auto s = getSelectionStart();
        const auto e = getSelectionEnd();
        return text.substr(s, e - s);
    }

    void TextEdit::deleteSelection() {
        const auto s = getSelectionStart();
        const auto e = getSelectionEnd();
        replaceText(s, e, {});
        selStart = s;
        selAnchor = s;
    }

    void TextEdit::syncDisplay() {
        if (textBox == nullptr) {
            return;
        }
        selStart = boundaryAt(text, std::min(selStart, static_cast<uint32>(text.size())));
        if (selStart < startPos) {
            startPos = selStart;
        }
        computeNDispChar();
        while (selStart > startPos + nDispChar && startPos < text.size()) {
            startPos = nextBoundary(text, startPos);
            computeNDispChar();
        }
        textBox->setText(displayText(startPos, nDispChar));
        box->refresh();
        refreshSelection();
    }

    float TextEdit::textOriginX() const {
        if (textBox == nullptr) {
            return rect.x;
        }
        auto x = textBox->getRect().x;
        if (getEffectiveLayoutDirection() == TextDirection::RTL) {
            const auto size = getFont()->getSize(textBox->getText(), getFontScale(), getEffectiveLayoutDirection());
            x += std::max(0.0f, textBox->getWidth() - static_cast<float>(size.x) / getAspectRatio());
        }
        return x;
    }

    float TextEdit::getCaretX() const {
        if (textBox == nullptr) {
            return rect.x;
        }
        const auto position = selStart <= startPos ? 0u : std::min(selStart - startPos, nDispChar);
        for (const auto &caret : getFont()->caretPositions(textBox->getText(), getEffectiveLayoutDirection())) {
            if (caret.index == position) {
                return textOriginX() + caret.x * getFontScale() * getFont()->getFontSize() / getAspectRatio();
            }
        }
        return textOriginX();
    }

    std::vector<Rect> TextEdit::getSelectionRects() const {
        std::vector<Rect> rectangles;
        if (!hasSelection() || textBox == nullptr) {
            return rectangles;
        }
        const auto &displayed = textBox->getText();
        const auto begin = getSelectionStart() <= startPos ? 0u : getSelectionStart() - startPos;
        const auto end = std::min(getSelectionEnd() <= startPos ? 0u : getSelectionEnd() - startPos, nDispChar);
        const auto boundaries = Font::textBoundaries(displayed);
        const auto glyphs = getFont()->shape(displayed, getEffectiveLayoutDirection());
        const auto scale = getFontScale() * getFont()->getFontSize() / getAspectRatio();
        float x = textOriginX();
        for (std::size_t i = 0; i < glyphs.size();) {
            const auto &glyph = glyphs[i];
            float advance = 0;
            auto j = i;
            while (j < glyphs.size() && glyphs[j].begin == glyph.begin && glyphs[j].end == glyph.end) {
                advance += glyphs[j++].advance * scale;
            }
            if (end > glyph.begin && begin < glyph.end) {
                const auto first = std::ranges::lower_bound(boundaries, glyph.begin);
                const auto last = std::ranges::lower_bound(boundaries, glyph.end);
                const auto intervals = std::distance(first, last);
                if (intervals > 0) {
                    const auto a = std::lower_bound(first, last, std::max(begin, glyph.begin));
                    const auto b = std::lower_bound(first, last, std::min(end, glyph.end));
                    auto left = static_cast<float>(std::distance(first, a)) / intervals;
                    auto right = static_cast<float>(std::distance(first, b)) / intervals;
                    if (glyph.rtl) {
                        const auto l = 1.0f - right;
                        right = 1.0f - left;
                        left = l;
                    }
                    rectangles.push_back(
                        {x + advance * left, textBox->getRect().y, advance * (right - left), textBox->getHeight()});
                }
            }
            x += advance;
            i = j;
        }
        return rectangles;
    }

    uint32 TextEdit::characterIndexAt(const float x) const {
        if (textBox == nullptr) {
            return selStart;
        }
        const auto scale = getFontScale() * getFont()->getFontSize() / getAspectRatio();
        auto distance = std::numeric_limits<float>::max();
        uint32 result = startPos;
        for (const auto &caret : getFont()->caretPositions(textBox->getText(), getEffectiveLayoutDirection())) {
            const auto d = std::abs(textOriginX() + caret.x * scale - x);
            if (d < distance) {
                distance = d;
                result = startPos + caret.index;
            }
        }
        return passwordMode ? boundaryAt(text, result) : result;
    }

    void TextEdit::moveCaretVisually(const bool right) {
        if (passwordMode) {
            selStart = right ? nextBoundary(text, selStart) : previousBoundary(text, selStart);
            return;
        }
        const auto carets = getFont()->caretPositions(text, getEffectiveLayoutDirection());
        auto current = 0.0f;
        for (const auto &caret : carets) {
            if (caret.index == selStart) {
                current = caret.x;
                break;
            }
        }
        auto distance = std::numeric_limits<float>::max();
        for (const auto &caret : carets) {
            const auto delta = right ? caret.x - current : current - caret.x;
            if (delta > 0.00001f && delta < distance) {
                distance = delta;
                selStart = caret.index;
            }
        }
    }

    void TextEdit::setResources(const std::string &resource) {
        if (box == nullptr) {
            box = create<Box>(resource + ";style=LOWERED", Alignment::FILL);
            box->skipInvisibleChildren(true);
            if (clearButton) {
                box->setPadding(2);
                crossMark = box->create<CrossMark>("", Alignment::RIGHT);
                crossMark->setConsumeMouseEvent(true);
                crossMark->setVisible(!text.empty());
            }
            textBox = box->create<Text>(Alignment::HCENTER, displayText(0, text.size()));
        }
        selStart = 0;
        selAnchor = 0;
        startPos = 0;
        computeNDispChar();
        textBox->setText(displayText(0, nDispChar));
    }

    bool TextEdit::eventTextInput(const std::string &newText) {
        const auto consumed = passwordMode || Widget::eventTextInput(newText);
        if (isReadOnly() || getNativeWindow().getInputModifiers().ctrl) {
            return consumed;
        }
        insertText(newText);
        return true;
    }

    void TextEdit::insertText(const std::string &newText) {
        setFreezed(true);
        const auto from = hasSelection() ? getSelectionStart() : selStart;
        const auto to = hasSelection() ? getSelectionEnd() : selStart;
        replaceText(from, to, newText);
        selStart = from + static_cast<uint32>(newText.length());
        selAnchor = selStart;
        setFreezed(false);
        syncDisplay();
    }

    void TextEdit::replaceText(
        uint32 from,
        uint32 to,
        std::string_view replacement) {
        std::string updated;
        updated.reserve(text.size() - (to - from) + replacement.size());
        updated.append(text, 0, from);
        updated.append(replacement);
        updated.append(text, to);
        setText(updated);
        if (passwordMode) {
            eraseContents(updated);
        }
    }

    bool TextEdit::eventKeyDown(const KeyCode key) {
        Widget::eventKeyDown(key);

        if (key == KeyCode::escape || key == KeyCode::enter || key == KeyCode::keypadEnter || key == KeyCode::tab) {
            return false;
        }

        const auto ctrl = getNativeWindow().getInputModifiers().ctrl;
        const auto shift = getNativeWindow().getInputModifiers().shift;

        if (ctrl && ((key == KeyCode::a) || (key == KeyCode::q))) {
            selAnchor = 0;
            selStart = static_cast<uint32>(text.length());
            syncDisplay();
            return true;
        }
        if (ctrl && (key == KeyCode::c)) {
            if (!passwordMode && hasSelection()) {
                getNativeWindow().setClipboardText(getSelectedText());
            }
            return true;
        }
        if (ctrl && (key == KeyCode::x) && !isReadOnly()) {
            if (hasSelection()) {
                if (!passwordMode) {
                    getNativeWindow().setClipboardText(getSelectedText());
                }
                setFreezed(true);
                deleteSelection();
                setFreezed(false);
                syncDisplay();
            }
            return true;
        }
        if (ctrl && (key == KeyCode::v) && !isReadOnly()) {
            if (passwordMode) {
                return true;
            }
            getNativeWindow().requestClipboardText([target = weak_from_this()](std::string text) {
                const auto edit = std::static_pointer_cast<TextEdit>(target.lock());
                std::erase(text, '\r');
                std::erase(text, '\n');
                if (edit && edit->isFocused() && !edit->isReadOnly() && !edit->passwordMode && !text.empty()) {
                    edit->insertText(text);
                }
            });
            return true;
        }

        const auto isNavKey = (key == KeyCode::left) || (key == KeyCode::right) || (key == KeyCode::home) ||
                              (key == KeyCode::end);
        if (isReadOnly() && !isNavKey) {
            return false;
        }

        const auto collapseSelection = [&](const bool right) {
            const auto first = getSelectionStart();
            const auto last = getSelectionEnd();
            if (passwordMode) {
                selStart = right ? last : first;
                return;
            }
            auto edge = right ? -std::numeric_limits<float>::max() : std::numeric_limits<float>::max();
            for (const auto &caret : getFont()->caretPositions(text, getEffectiveLayoutDirection())) {
                if (caret.index < first || caret.index > last) {
                    continue;
                }
                if (right ? caret.x > edge : caret.x < edge) {
                    edge = caret.x;
                    selStart = caret.index;
                }
            }
        };
        setFreezed(true);
        if (key == KeyCode::left) {
            if (ctrl) {
                selStart = wordBoundary(text, selStart, false);
            } else if (!shift && hasSelection()) {
                collapseSelection(false);
            } else {
                moveCaretVisually(false);
            }
            if (!shift) {
                selAnchor = selStart;
            }
        } else if (key == KeyCode::right) {
            if (ctrl) {
                selStart = wordBoundary(text, selStart, true);
            } else if (!shift && hasSelection()) {
                collapseSelection(true);
            } else {
                moveCaretVisually(true);
            }
            if (!shift) {
                selAnchor = selStart;
            }
        } else if (key == KeyCode::end) {
            selStart = text.length();
            if (!shift) {
                selAnchor = selStart;
            }
        } else if (key == KeyCode::home) {
            selStart = 0;
            if (!shift) {
                selAnchor = selStart;
            }
        } else if (key == KeyCode::backspace) {
            if (hasSelection()) {
                deleteSelection();
            } else if (selStart > 0) {
                const auto end = selStart;
                selStart = previousBoundary(text, selStart);
                replaceText(selStart, end, {});
                selAnchor = selStart;
            }
        } else if (key == KeyCode::deleteKey) {
            if (hasSelection()) {
                deleteSelection();
            } else if (selStart < text.length()) {
                replaceText(selStart, nextBoundary(text, selStart), {});
                selAnchor = selStart;
            }
        } else {
            setFreezed(false);
            return true;
        }
        setFreezed(false);
        syncDisplay();
        return true;
    }

    bool TextEdit::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if ((button == MouseButton::left) && isEnabled() && isVisible() && !isReadOnly() && (crossMark != nullptr) &&
            crossMark->isVisible() && crossMark->getRect().contains(x, y)) {
            setFocus();
            setText("");
            return true;
        }
        const auto consumed = Widget::eventMouseDown(button, x, y);
        if ((button == MouseButton::left) && isEnabled() && isVisible() && rect.contains(x, y)) {
            const auto shift = getNativeWindow().getInputModifiers().shift;
            selStart = characterIndexAt(x);
            if (!shift) {
                selAnchor = selStart;
            }
            selecting = true;
            refreshSelection();
        }
        return consumed;
    }

    bool TextEdit::eventMouseMove(
        const uint32 buttonsState,
        const float x,
        const float y) {
        const auto consumed = Widget::eventMouseMove(buttonsState, x, y);
        if (selecting && (buttonsState & static_cast<uint32>(MouseButton::left))) {
            selStart = characterIndexAt(x);
            refreshSelection();
        }
        return consumed;
    }

    bool TextEdit::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::left) {
            selecting = false;
        }
        return Widget::eventMouseUp(button, x, y);
    }

    void TextEdit::eventResize() {
        Widget::eventResize();
        if ((box == nullptr) || (textBox == nullptr)) {
            return;
        }
        computeNDispChar();
        const auto &displayed = displayText(startPos, nDispChar);
        if (displayed != textBox->getText()) {
            textBox->setText(displayed);
        }
    }

    void TextEdit::eventLostFocus() {
        selecting = false;
        refreshSelection(); // force the caret to disapear
        Widget::eventLostFocus();
    }
}
