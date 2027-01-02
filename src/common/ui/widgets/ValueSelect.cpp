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

module etabli.ui.value_select;

import etabli.utils;
import std;
import etabli.ui.event;

namespace etabli::ui {

    ValueSelect::ValueSelect(
        const Type type,
        const float min,
        const float max,
        const float value,
        const float step)
        : Widget{type},
          min{min},
          max{max},
          value{value},
          step{step} {}

    void ValueSelect::setMin(const float min) {
        if (this->min == min) return;
        if (min > max) return;
        this->min = min;
        if (value < min) {
            setValue(min);
        }
        resizeChildren();
        eventRangeChange();
        refresh();
        ctx().events.push(UIEvent::OnRangeChange, {.min = min, .max = max, .value = value}, id);
    }

    void ValueSelect::setMax(const float max) {
        if (this->max == max) return;
        if (max < min) return;
        this->max = max;
        if (value > max) {
            setValue(max);
        }
        resizeChildren();
        eventRangeChange();
        ctx().events.push(UIEvent::OnRangeChange, {.min = min, .max = max, .value = value}, id);
    }

    void ValueSelect::setValue(const float value) {
        if (this->value == value) {
            return;
        }
        const auto prev = this->value;
        this->value = value;
        if (this->value < min) {
            this->value = min;
        }
        if (this->value > max) {
            this->value = max;
        }
        eventRangeChange();
        refresh();
        if (parent) {
            parent->refresh();
        }
        ctx().events.push(UIEvent::OnValueChange, {.value = this->value, .previous = prev}, id);
    }

    void ValueSelect::setStep(const float step) {
        if (this->step == step) return;
        require([&] { return step != 0; }, "ValueSelect: can't use a step of 0");
        this->step = step;
        eventRangeChange();
        refresh();
    }

    void ValueSelect::eventResize() {
        Widget::eventResize();
        eventRangeChange();
    }

    void ValueSelect::eventRangeChange() {
        ctx().events.push(UIEvent::OnRangeChange, {.min = min, .max = max, .value = value}, id);
    }

    void ValueSelect::eventValueChange(const float prev) {
        // UIEventValue & not UIEventRange : the payload of UIEvent::OnValueChange, cf setValue()
        ctx().events.push(UIEvent::OnValueChange, {.value = value, .previous = prev}, id);
    }

}
