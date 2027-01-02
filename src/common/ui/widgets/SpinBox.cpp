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

module etabli.ui.spin_box;

import std;
import etabli.main_loop;

import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;

namespace etabli::ui {

    SpinBox::SpinBox(
        const float min,
        const float max,
        const float value,
        const float step)
        : ValueSelect{
              SPINBOX,
              min,
              max,
              value,
              step} {}

    SpinBox::SpinBox(
        const NumberMode mode,
        const double value)
        : ValueSelect{
              SPINBOX,
              0.0f,
              100.0f,
              0.0f,
              1.0f},
          numberMode{mode},
          initialNumber{value} {}

    void SpinBox::setResources(const std::string &resTextEdit) {
        if (textEdit != nullptr) {
            return;
        }
        buttons = create<SpinButtons>(buttonsResource(), buttonsAlignment());
        buttons->setRepeatDelay(repeatDelay);
        buttons->setRepeatInterval(repeatInterval);
        if (numberMode) {
            numberEdit = create<NumberEdit>(
                resTextEdit,
                Alignment::FILL,
                initialNumber,
                *numberMode == NumberMode::INTEGER);
            numberEdit->setDecimalPlaces(decimalPlaces);
            textEdit = numberEdit;
        } else {
            textEdit = create<TextEdit>(resTextEdit, Alignment::FILL);
        }
        textEdit->setReadOnly(readOnly);
        updateText();
        subscribe(UIEvent::OnStep, buttons->id, [this](const EventMessage<UIEventStep> &event) {
            increment(event.payload.steps);
        });
        subscribe(UIEvent::OnKeyDown, textEdit->id, [this](const EventMessage<UIEventKeyb> &event) {
            switch (event.payload.key) {
            case KeyCode::up:
                increment(1.0f);
                break;
            case KeyCode::down:
                increment(-1.0f);
                break;
            case KeyCode::enter:
                if (!numberEdit) {
                    commitText();
                }
                break;
            default:
                break;
            }
        });
        if (!numberEdit) {
            subscribe(UIEvent::OnLostFocus, textEdit->id, [this](auto) { commitText(); });
        }
    }

    void SpinBox::increment(const float steps) {
        if (!numberEdit) {
            setValue(value + steps * step);
            return;
        }
        if (readOnly || !isEnabled()) {
            return;
        }
        numberEdit->commit();
        auto current = numberEdit->getValue();
        if (*numberMode == NumberMode::DECIMAL && decimalPlaces &&
            std::abs(current) <= std::numeric_limits<float>::max()) {
            const auto decimal = NumberEdit::parseNumber(std::format("{:.{}f}", current, *decimalPlaces));
            if (decimal && std::abs(*decimal) <= std::numeric_limits<float>::max() &&
                static_cast<double>(static_cast<float>(*decimal)) == current) {
                current = *decimal;
            }
        }
        const auto number = current + steps * (*numberMode == NumberMode::INTEGER ? 1.0 : 0.1);
        if (std::isfinite(number)) {
            numberEdit->setEditedValue(number);
        }
    }

    std::shared_ptr<Button> SpinBox::getUpButton() const {
        return buttons == nullptr ? nullptr : buttons->getUpButton();
    }

    std::shared_ptr<Button> SpinBox::getDownButton() const {
        return buttons == nullptr ? nullptr : buttons->getDownButton();
    }

    void SpinBox::setRepeatDelay(const uint32 milliseconds) {
        repeatDelay = milliseconds;
        if (buttons != nullptr) {
            buttons->setRepeatDelay(milliseconds);
        }
    }

    void SpinBox::setRepeatInterval(const uint32 milliseconds) {
        repeatInterval = milliseconds;
        if (buttons != nullptr) {
            buttons->setRepeatInterval(milliseconds);
        }
    }

    std::string SpinBox::getText() const {
        if (numberEdit) {
            return numberEdit->getText();
        }
        return std::format("{:.{}f}", value, precision);
    }

    void SpinBox::setPrecision(const uint32 precision) {
        if (this->precision == precision) {
            return;
        }
        this->precision = precision;
        updateText();
    }

    void SpinBox::setDecimalPlaces(const std::optional<uint32> digits) {
        if (digits && *digits > std::numeric_limits<double>::max_digits10) {
            throw std::runtime_error("SpinBox decimal places exceed double::max_digits10");
        }
        if (numberEdit) {
            numberEdit->setDecimalPlaces(digits);
        }
        decimalPlaces = digits;
    }

    void SpinBox::setReadOnly(const bool readOnly) {
        this->readOnly = readOnly;
        if (textEdit != nullptr) {
            textEdit->setReadOnly(readOnly);
        }
    }

    void SpinBox::setButtonsWidth(const float width) {
        if (buttonsWidth == width) {
            return;
        }
        buttonsWidth = width;
        if (buttons == nullptr) {
            return;
        }
        getStyle().addResource(*buttons, buttonsResource());
        refresh();
    }

    Alignment SpinBox::buttonsAlignment() const {
        return buttonsPlacement == LEFT ? Alignment::LEFT : Alignment::RIGHT;
    }

    void SpinBox::setButtonsPlacement(const ButtonsPlacement placement) {
        if (buttonsPlacement == placement) {
            return;
        }
        buttonsPlacement = placement;
        if (buttons == nullptr) {
            return;
        }
        buttons->setAlignment(buttonsAlignment());
        refresh();
    }

    std::string SpinBox::buttonsResource() const { return "width=" + std::to_string(buttonsWidth / getAspectRatio()); }

    void SpinBox::updateText() const {
        if (textEdit == nullptr || numberEdit) {
            return;
        }
        textEdit->setText(getText());
    }

    void SpinBox::commitText() {
        if (textEdit == nullptr) {
            return;
        }
        const auto &text = textEdit->getText();
        try {
            auto parsed = std::size_t{0};
            const auto typed = std::stof(text, &parsed);
            if (parsed == text.size()) {
                setValue(typed);
            }
        } catch (const std::exception &) {
        }
        updateText();
    }

    void SpinBox::eventRangeChange() {
        ValueSelect::eventRangeChange();
        updateText();
    }

    bool SpinBox::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::wheel) {
            if (!isEnabled() || !isVisible() || !getRect().contains(x, y)) {
                return false;
            }
            increment(1.0f);
            return true;
        }
        return ValueSelect::eventMouseDown(button, x, y);
    }

    bool SpinBox::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::wheel) {
            if (!isEnabled() || !isVisible() || !getRect().contains(x, y)) {
                return false;
            }
            increment(-1.0f);
            return true;
        }
        return ValueSelect::eventMouseUp(button, x, y);
    }

}
