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

module etabli.ui.slider;

import std;
import etabli.ui.alignment;

namespace etabli::ui {

    Slider::Slider(
        const Type type,
        const float min,
        const float max,
        const float value,
        const float step)
        : Slider{
              SLIDER,
              type,
              min,
              max,
              value,
              step} {}

    Slider::Slider(
        const Widget::Type widgetType,
        const Type type,
        const float min,
        const float max,
        const float value,
        const float step)
        : ValueSelect{
              widgetType,
              min,
              max,
              value,
              step},
          type{type} {
        allowFocus = true;
        consumeMouseEvent = true;
        mouseMoveOnFocus = true;
    }

    void Slider::setResources(
        const std::string &resTrack,
        const std::string &resFill,
        const std::string &resGrip) {
        if (track != nullptr) {
            return;
        }
        track = create<Box>(resTrack, Alignment::NONE);
        fill = create<Box>(resFill, Alignment::NONE);
        grip = create<Box>(resGrip, Alignment::NONE);
        update();
    }

    void Slider::setGripSize(const float size) {
        if (gripSize == size) {
            return;
        }
        gripSize = size;
        update();
    }

    void Slider::setTrackSize(const float size) {
        if (trackSize == size) {
            return;
        }
        trackSize = size;
        update();
    }

    void Slider::eventRangeChange() {
        ValueSelect::eventRangeChange();
        update();
    }

    float Slider::travel(
        const float length,
        const float gripLength) {
        return std::max(0.0f, length - gripLength - EDGE_MARGIN);
    }

    void Slider::update() {
        if (track == nullptr) {
            return;
        }
        const auto &rect = getRect();
        const auto aspectRatio = getAspectRatio();
        const auto ratio = max > min ? std::clamp((value - min) / (max - min), 0.0f, 1.0f) : 0.0f;
        if (type == HORIZONTAL) {
            const auto gripHeight = std::min(rect.height, gripSize);
            const auto gripWidth = std::min(rect.width, gripHeight / aspectRatio);
            const auto thickness = std::min(rect.height, trackSize);
            const auto trackY = rect.y + (rect.height - thickness) / 2.0f;
            const auto position = EDGE_MARGIN / 2.0f + ratio * travel(rect.width, gripWidth);
            track->setSize(rect.width, thickness);
            track->setPos(rect.x, trackY);
            fill->setSize(position + gripWidth / 2.0f, thickness);
            fill->setPos(rect.x, trackY);
            grip->setSize(gripWidth, gripHeight);
            grip->setPos(rect.x + position, rect.y + (rect.height - gripHeight) / 2.0f);
        } else {
            const auto gripWidth = std::min(rect.width, gripSize / aspectRatio);
            const auto gripHeight = std::min(rect.height, gripWidth * aspectRatio);
            const auto thickness = std::min(rect.width, trackSize / aspectRatio);
            const auto trackX = rect.x + (rect.width - thickness) / 2.0f;
            const auto position = EDGE_MARGIN / 2.0f + ratio * travel(rect.height, gripHeight);
            track->setSize(thickness, rect.height);
            track->setPos(trackX, rect.y);
            fill->setSize(thickness, position + gripHeight / 2.0f);
            fill->setPos(trackX, rect.y);
            grip->setSize(gripWidth, gripHeight);
            grip->setPos(rect.x + (rect.width - gripWidth) / 2.0f, rect.y + position);
        }
        track->refresh();
        fill->refresh();
        grip->refresh();
    }

    void Slider::setValueAt(
        const float x,
        const float y) {
        if (grip == nullptr) {
            return;
        }
        const auto &rect = getRect();
        const auto gripLength = type == HORIZONTAL ? grip->getWidth() : grip->getHeight();
        const auto length = travel(type == HORIZONTAL ? rect.width : rect.height, gripLength);
        if (length <= 0.0f) {
            return;
        }
        const auto offset = (type == HORIZONTAL ? x - rect.x : y - rect.y) - gripLength / 2.0f - EDGE_MARGIN / 2.0f;
        const auto selected = min + std::clamp(offset / length, 0.0f, 1.0f) * (max - min);
        setValue(step > 0.0f ? min + std::round((selected - min) / step) * step : selected);
    }

    bool Slider::scrollWithWheel(
        const float x,
        const float y,
        const float notches) {
        if (!isEnabled() || !isVisible() || (max <= min) || !getRect().contains(x, y)) {
            return false;
        }
        setValue(value + notches * step);
        return true;
    }

    bool Slider::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::wheel) {
            return scrollWithWheel(x, y, 1.0f);
        }
        const auto consumed = ValueSelect::eventMouseDown(button, x, y);
        if (!isEnabled() || !isVisible() || !getRect().contains(x, y)) {
            return consumed;
        }
        dragging = true;
        setValueAt(x, y);
        return true;
    }

    bool Slider::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::wheel) {
            return scrollWithWheel(x, y, -1.0f);
        }
        dragging = false;
        return ValueSelect::eventMouseUp(button, x, y);
    }

    bool Slider::eventMouseMove(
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
