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

module etabli.ui.number_edit;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.native_window;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text_edit;
import etabli.window_event;

namespace etabli::ui {

    bool isPartialNumber(const std::string_view text) {
        std::size_t pos{0};
        if (pos < text.size() && (text[pos] == '+' || text[pos] == '-')) {
            ++pos;
        }
        const auto digits = [&] {
            const auto begin = pos;
            while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
                ++pos;
            }
            return pos != begin;
        };
        auto mantissa = digits();
        if (pos < text.size() && text[pos] == '.') {
            ++pos;
            mantissa = digits() || mantissa;
        }
        if (pos < text.size() && (text[pos] == 'e' || text[pos] == 'E')) {
            if (!mantissa) {
                return false;
            }
            ++pos;
            if (pos < text.size() && (text[pos] == '+' || text[pos] == '-')) {
                ++pos;
            }
            digits();
        }
        return pos == text.size();
    }

    NumberEdit::NumberEdit(
        const double value,
        const bool integer)
        : TextEdit{
              NUMBEREDIT,
              "",
              false},
          value{value},
          integer{integer} {
        setValue(value);
    }

    float NumberEdit::getFloatValue() const {
        if (std::abs(value) > std::numeric_limits<float>::max()) {
            throw std::out_of_range("NumberEdit value exceeds the finite float range");
        }
        return static_cast<float>(value);
    }

    void NumberEdit::setValue(const double number) {
        if (!std::isfinite(number) || (integer && std::trunc(number) != number)) {
            throw std::runtime_error("Invalid NumberEdit value");
        }
        const auto previous = value;
        value = number;
        updateText();
        if (value != previous && isAttached()) {
            ctx().events.push(UIEvent::OnNumberChange, {.value = value, .previous = previous}, id);
        }
    }

    void NumberEdit::setPrecision(const uint32 digits) {
        if (digits < 1 || digits > std::numeric_limits<double>::max_digits10) {
            throw std::invalid_argument("NumberEdit precision must be between 1 and double::max_digits10");
        }
        precision = digits;
        updateText();
    }

    void NumberEdit::setDecimalPlaces(const std::optional<uint32> digits) {
        if (digits && *digits > std::numeric_limits<double>::max_digits10) {
            throw std::runtime_error("NumberEdit decimal places exceed double::max_digits10");
        }
        decimalPlaces = digits;
        updateText();
    }

    void NumberEdit::setEditedValue(const double number) {
        constexpr double zeroThreshold = 1e-12;
        setValue(decimalPlaces && !integer && std::abs(number) <= zeroThreshold ? 0.0 : number);
    }

    void NumberEdit::setFixedDecimalsWhileEditing(const bool enabled) {
        fixedDecimalsWhileEditing = enabled;
        updateText();
    }

    void NumberEdit::setSuffix(const std::string &suffix) {
        this->suffix = suffix;
        updateText();
    }

    void NumberEdit::updateText() {
        const auto digits = editing ? std::numeric_limits<double>::max_digits10 : precision;
        const auto displaySuffix = editing ? std::string_view{} : std::string_view{suffix};
        if (integer) {
            formattedText = std::format("{:.0f}{}", value, displaySuffix);
        } else if (decimalPlaces && (!editing || fixedDecimalsWhileEditing)) {
            formattedText = std::format("{:.{}f}{}", value, *decimalPlaces, displaySuffix);
        } else {
            formattedText = std::format("{:.{}g}{}", value, digits, displaySuffix);
        }
        TextEdit::setText(formattedText);
    }

    std::optional<double> NumberEdit::parseNumber(std::string_view text) {
        while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
            text.remove_prefix(1);
        }
        while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
            text.remove_suffix(1);
        }
        if (text.empty()) {
            return std::nullopt;
        }
        if (text.front() == '+') {
            text.remove_prefix(1);
            if (text.empty() || text.front() == '-' || text.front() == '+') {
                return std::nullopt;
            }
        }
        double number{};
        const auto result = std::from_chars(text.data(), text.data() + text.size(), number, std::chars_format::general);
        if (result.ec != std::errc{} || result.ptr != text.data() + text.size() || !std::isfinite(number)) {
            return std::nullopt;
        }
        return number;
    }

    bool NumberEdit::commit() {
        if (isReadOnly()) {
            return false;
        }
        if (text == formattedText) {
            return true;
        }
        auto typed = std::string_view(text);
        if (!suffix.empty() && typed.ends_with(suffix)) {
            typed.remove_suffix(suffix.size());
        }
        const auto number = parseNumber(typed);
        if (!number || (integer && std::trunc(*number) != *number)) {
            updateText();
            return false;
        }
        setEditedValue(*number);
        return true;
    }

    bool NumberEdit::acceptsInsertion(const std::string &inserted) const {
        const auto from = hasSelection() ? getSelectionStart() : selStart;
        const auto to = hasSelection() ? getSelectionEnd() : selStart;
        return isPartialNumber(text.substr(0, from) + inserted + text.substr(to));
    }

    bool NumberEdit::eventTextInput(const std::string &inserted) {
        if (!isReadOnly() && !acceptsInsertion(inserted)) {
            Widget::eventTextInput(inserted);
            return true;
        }
        return TextEdit::eventTextInput(inserted);
    }

    bool NumberEdit::eventKeyDown(const KeyCode key) {
        if (!isReadOnly()) {
            if (key == KeyCode::enter || key == KeyCode::keypadEnter) {
                TextEdit::eventKeyDown(key);
                commit();
                return true;
            }
            if (key == KeyCode::escape) {
                TextEdit::eventKeyDown(key);
                updateText();
                return true;
            }
            const auto ctrl = getNativeWindow().getInputModifiers().ctrl;
            if (ctrl && key == KeyCode::v) {
                Widget::eventKeyDown(key);
                getNativeWindow().requestClipboardText([target = weak_from_this()](std::string text) {
                    const auto edit = std::static_pointer_cast<NumberEdit>(target.lock());
                    std::erase(text, '\r');
                    std::erase(text, '\n');
                    if (edit && edit->isFocused() && !edit->isReadOnly() && !text.empty() &&
                        edit->acceptsInsertion(text)) {
                        edit->insertText(text);
                    }
                });
                return true;
            }
        }
        return TextEdit::eventKeyDown(key);
    }

    void NumberEdit::eventGotFocus() {
        TextEdit::eventGotFocus();
        if (!isReadOnly()) {
            editing = true;
            updateText();
            selectAll();
        }
    }

    void NumberEdit::eventLostFocus() {
        if (!isReadOnly()) {
            commit();
        }
        editing = false;
        updateText();
        TextEdit::eventLostFocus();
    }
}
