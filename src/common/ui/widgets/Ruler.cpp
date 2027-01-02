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

module etabli.ui.ruler;

import std;

namespace etabli::ui {

    Ruler::Ruler(
        const Orientation orientation,
        const float min,
        const float max,
        const float value,
        const float step,
        const Scale scale)
        : ValueSelect{
              RULER,
              min,
              max,
              std::clamp(
                  value,
                  min,
                  max),
              step},
          orientation{orientation},
          scale{scale} {
        allowFocus = true;
        consumeMouseEvent = true;
        mouseMoveOnFocus = true;
        drawBackground = false;
    }

    void Ruler::setValue(const float value) { setValue(value, true); }

    void Ruler::setValue(
        const float value,
        const bool notify) {
        if (!std::isfinite(value)) {
            return;
        }
        const auto next = std::clamp(value, min, max);
        if (this->value == next) {
            return;
        }
        if (notify) {
            ValueSelect::setValue(next);
        } else {
            this->value = next;
            refresh();
        }
    }

    void Ruler::setOrientation(const Orientation orientation) {
        if (this->orientation == orientation) {
            return;
        }
        this->orientation = orientation;
        dragging = false;
        refresh();
    }

    void Ruler::setScale(const Scale scale) {
        if (this->scale == scale) {
            return;
        }
        this->scale = scale;
        refresh();
    }

    void Ruler::setBackgroundColor(const std::optional<Color> color) {
        backgroundColor = color;
        refresh();
    }

    void Ruler::setScaleColor(const std::optional<Color> color) {
        scaleColor = color;
        refresh();
    }

    void Ruler::eventRangeChange() {
        ValueSelect::eventRangeChange();
        refresh();
    }

    float Ruler::getValueRatio() const {
        if (max <= min) {
            return 0.0f;
        }
        const auto current = std::clamp(value, min, max);
        if (scale == LOGARITHMIC && min > 0.0f) {
            return (std::log(current) - std::log(min)) / (std::log(max) - std::log(min));
        }
        return (current - min) / (max - min);
    }

    void Ruler::selectValue(
        const float x,
        const float y) {
        const auto &rect = getRect();
        const auto horizontal = orientation == HORIZONTAL;
        const auto aspect = getAspectRatio();
        if (aspect <= 0.0f) {
            return;
        }
        const auto margin = horizontal ? 16.0f / aspect : 16.0f;
        const auto length = (horizontal ? rect.width : rect.height) - 2.0f * margin;
        if (length <= 0.0f || max <= min) {
            return;
        }
        const auto offset = horizontal ? x - rect.x : y - rect.y;
        const auto t = std::clamp((offset - margin) / length, 0.0f, 1.0f);
        const auto selected = t == 0.0f   ? min
                              : t == 1.0f ? max
                              : scale == LOGARITHMIC && min > 0.0f
                                  ? std::exp(std::log(min) + t * (std::log(max) - std::log(min)))
                                  : min + t * (max - min);
        setValue(step > 0.0f ? min + std::round((selected - min) / step) * step : selected);
    }

    bool Ruler::onMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (button != MouseButton::left || !isEnabled() || !isVisible() || !getRect().contains(x, y)) {
            return false;
        }
        dragging = true;
        selectValue(x, y);
        return true;
    }

    bool Ruler::onMouseUp(
        const MouseButton button,
        const float,
        const float) {
        if (button != MouseButton::left) {
            return false;
        }
        dragging = false;
        return true;
    }

    bool Ruler::eventMouseMove(
        const uint32 buttons,
        const float x,
        const float y) {
        if (!isEnabled() || !isVisible() || !(buttons & static_cast<uint32>(MouseButton::left))) {
            dragging = false;
        }
        if (!dragging) {
            return Widget::eventMouseMove(buttons, x, y);
        }
        selectValue(x, y);
        return true;
    }
}
