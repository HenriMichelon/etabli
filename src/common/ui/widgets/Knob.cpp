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

module etabli.ui.knob;

import std;
import etabli.ui.core;

namespace etabli::ui {

    constexpr float DEG_TO_RAD{std::numbers::pi_v<float> / 180.0f};

    Knob::Knob(
        const float min,
        const float max,
        const float value,
        const float step)
        : ValueSelect{
              KNOB,
              min,
              max,
              value,
              step} {
        allowFocus = true;
        consumeMouseEvent = true;
        mouseMoveOnFocus = true;
    }

    void Knob::setStartAngle(const float degrees) {
        if (startAngle != degrees) {
            startAngle = degrees;
            refresh();
        }
    }

    void Knob::setSweepAngle(const float degrees) {
        if (sweepAngle != degrees) {
            sweepAngle = degrees;
            refresh();
        }
    }

    void Knob::setDivisions(const uint32 divisions) {
        if (this->divisions != divisions) {
            this->divisions = divisions;
            refresh();
        }
    }

    void Knob::setTicksVisible(const bool visible) {
        if (ticksVisible != visible) {
            ticksVisible = visible;
            refresh();
        }
    }

    void Knob::setLabelsVisible(const bool visible) {
        if (labelsVisible != visible) {
            labelsVisible = visible;
            refresh();
        }
    }

    void Knob::setPrecision(const uint32 precision) {
        if (this->precision != precision) {
            this->precision = precision;
            refresh();
        }
    }

    void Knob::setTickLength(const float length) {
        if (tickLength != length) {
            tickLength = length;
            refresh();
        }
    }

    void Knob::setTickWidth(const float width) {
        if (tickWidth != width) {
            tickWidth = width;
            refresh();
        }
    }

    void Knob::setTickGap(const float gap) {
        if (tickGap != gap) {
            tickGap = gap;
            refresh();
        }
    }

    void Knob::setLabelGap(const float gap) {
        if (labelGap != gap) {
            labelGap = gap;
            refresh();
        }
    }

    void Knob::setCursorWidth(const float width) {
        if (cursorWidth != width) {
            cursorWidth = width;
            refresh();
        }
    }

    void Knob::setCursorExtent(
        const float start,
        const float end) {
        if ((cursorStart == start) && (cursorEnd == end)) {
            return;
        }
        cursorStart = start;
        cursorEnd = end;
        refresh();
    }

    void Knob::measureLabels() const {
        const auto &font = labelsVisible && isAttached() ? getFont() : nullptr;
        if (font == nullptr) {
            labelWidth = 0.0f;
            labelHeight = 0.0f;
            measuredFont = nullptr;
            return;
        }
        const auto scale = getFontScale();
        if ((measuredFont == font.get()) && (measuredScale == scale) && (measuredMin == min) && (measuredMax == max) &&
            (measuredDivisions == divisions) && (measuredPrecision == precision)) {
            return;
        }
        labelWidth = 0.0f;
        float width, height;
        font->getSize("Ag", scale, width, height);
        labelHeight = height;
        for (auto index = 0u; index <= divisions; ++index) {
            font->getSize(labelOfTick(index), scale, width, height);
            labelWidth = std::max(labelWidth, width);
        }
        measuredFont = font.get();
        measuredScale = scale;
        measuredMin = min;
        measuredMax = max;
        measuredDivisions = divisions;
        measuredPrecision = precision;
    }

    float Knob::getLabelHeight() const {
        measureLabels();
        return labelHeight;
    }

    float Knob::getMaxLabelWidth() const {
        measureLabels();
        return labelWidth;
    }

    float Knob::getTicksBand() const { return ticksVisible ? tickGap + tickLength : 0.0f; }

    float Knob::getLabelsOffset() const {
        if (!labelsVisible) {
            return 0.0f;
        }
        return (ticksVisible ? tickGap + tickLength + labelGap : tickGap) + getLabelHeight() / 2.0f;
    }

    float Knob::getBandWidth() const {
        return labelsVisible ? getLabelsOffset() + getMaxLabelWidth() / 2.0f : getTicksBand();
    }

    float Knob::getBandHeight() const {
        return labelsVisible ? getLabelsOffset() + getLabelHeight() / 2.0f : getTicksBand();
    }

    Point2D Knob::getCenter() const {
        const auto &rect = getRect();
        return {rect.x + rect.width / 2.0f, rect.y + rect.height / 2.0f};
    }

    float Knob::getRadius() const {
        const auto &rect = getRect();
        return std::max(
            0.0f,
            std::min(rect.height / 2.0f - getBandHeight(), rect.width * getAspectRatio() / 2.0f - getBandWidth()));
    }

    float Knob::getTicksRadius() const { return getRadius() + tickGap; }

    float Knob::getLabelsRadius() const { return getRadius() + getLabelsOffset(); }

    float Knob::angleOf(const float value) const {
        const auto ratio = max > min ? std::clamp((value - min) / (max - min), 0.0f, 1.0f) : 0.0f;
        return (startAngle - ratio * sweepAngle) * DEG_TO_RAD;
    }

    Point2D Knob::pointAt(
        const float angle,
        const float distance) const {
        const auto center = getCenter();
        return {
            static_cast<float>(center.x) + distance * std::cos(angle) / getAspectRatio(),
            static_cast<float>(center.y) + distance * std::sin(angle)};
    }

    float Knob::valueOfTick(const uint32 index) const {
        if (divisions == 0) {
            return min;
        }
        return min + (max - min) * static_cast<float>(index) / static_cast<float>(divisions);
    }

    std::string Knob::labelOfTick(const uint32 index) const {
        return std::format("{:.{}f}", valueOfTick(index), precision);
    }

    void Knob::setValueAt(
        const float x,
        const float y) {
        if ((sweepAngle <= 0.0f) || (max <= min)) {
            return;
        }
        const auto center = getCenter();
        const auto dx = (x - static_cast<float>(center.x)) * getAspectRatio();
        const auto dy = y - static_cast<float>(center.y);
        if ((dx == 0.0f) && (dy == 0.0f)) {
            return;
        }
        const auto angle = std::atan2(dy, dx) / DEG_TO_RAD;
        auto offset = std::fmod(startAngle - angle, 360.0f);
        if (offset < 0.0f) {
            offset += 360.0f;
        }
        const auto current = (value - min) / (max - min);
        auto ratio = 0.0f;
        if (offset > sweepAngle) {
            inGap = true;
            ratio = dragging ? (current > 0.5f ? 1.0f : 0.0f)
                             : ((offset - sweepAngle) < (360.0f - offset) ? 1.0f : 0.0f);
        } else {
            ratio = offset / sweepAngle;
            if (dragging && inGap && (std::abs(ratio - current) > 0.5f)) {
                return;
            }
            inGap = false;
        }
        const auto selected = min + ratio * (max - min);
        setValue(step > 0.0f ? min + std::round((selected - min) / step) * step : selected);
    }

    bool Knob::scrollWithWheel(
        const float x,
        const float y,
        const float notches) {
        if (!isEnabled() || !isVisible() || (max <= min) || !getRect().contains(x, y)) {
            return false;
        }
        setValue(value + notches * step);
        return true;
    }

    bool Knob::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::wheel) {
            return scrollWithWheel(x, y, -1.0f);
        }
        const auto consumed = ValueSelect::eventMouseDown(button, x, y);
        if (!isEnabled() || !isVisible() || !getRect().contains(x, y)) {
            return consumed;
        }
        const auto outer = getRadius() + getTicksBand();
        const auto center = getCenter();
        const auto dx = (x - static_cast<float>(center.x)) * getAspectRatio();
        const auto dy = y - static_cast<float>(center.y);
        if (std::sqrt(dx * dx + dy * dy) > outer) {
            return consumed;
        }
        inGap = false;
        setValueAt(x, y);
        dragging = true;
        return true;
    }

    bool Knob::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::wheel) {
            return scrollWithWheel(x, y, 1.0f);
        }
        dragging = false;
        inGap = false;
        return ValueSelect::eventMouseUp(button, x, y);
    }

    bool Knob::eventMouseMove(
        const uint32 buttonsState,
        const float x,
        const float y) {
        if (dragging) {
            setValueAt(x, y);
            return true;
        }
        return ValueSelect::eventMouseMove(buttonsState, x, y);
    }

}
