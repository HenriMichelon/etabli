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

module etabli.ui.color_wheel;

import std;
import etabli.ui.event;

namespace etabli::ui {

    constexpr float TWO_PI{std::numbers::pi_v<float> * 2.0f};

    ColorWheel::ColorWheel(
        const float hue,
        const float saturation,
        const float brightness)
        : Widget{COLORWHEEL},
          hue{std::clamp(
              hue,
              0.0f,
              1.0f)},
          saturation{std::clamp(
              saturation,
              0.0f,
              1.0f)},
          brightness{std::clamp(
              brightness,
              0.0f,
              1.0f)} {
        allowFocus = true;
        consumeMouseEvent = true;
        mouseMoveOnFocus = true;
    }

    Color ColorWheel::fromHSV(
        const float hue,
        const float saturation,
        const float brightness,
        const float alpha) {
        const auto wrapped = std::fmod(std::fmod(hue, 1.0f) + 1.0f, 1.0f) * 6.0f;
        const auto sector = static_cast<int>(std::floor(wrapped)) % 6;
        const auto offset = wrapped - std::floor(wrapped);
        const auto p = brightness * (1.0f - saturation);
        const auto q = brightness * (1.0f - saturation * offset);
        const auto t = brightness * (1.0f - saturation * (1.0f - offset));
        switch (sector) {
        case 0:
            return {brightness, t, p, alpha};
        case 1:
            return {q, brightness, p, alpha};
        case 2:
            return {p, brightness, t, alpha};
        case 3:
            return {p, q, brightness, alpha};
        case 4:
            return {t, p, brightness, alpha};
        default:
            return {brightness, p, q, alpha};
        }
    }

    ColorWheel::Hsv ColorWheel::toHSV(const Color &color) {
        const auto red = static_cast<float>(color.r);
        const auto green = static_cast<float>(color.g);
        const auto blue = static_cast<float>(color.b);
        const auto highest = std::max({red, green, blue});
        const auto delta = highest - std::min({red, green, blue});
        auto hue = 0.0f;
        if (delta > 0.0f) {
            if (highest == red) {
                hue = std::fmod((green - blue) / delta, 6.0f);
            } else if (highest == green) {
                hue = (blue - red) / delta + 2.0f;
            } else {
                hue = (red - green) / delta + 4.0f;
            }
            hue /= 6.0f;
            if (hue < 0.0f) {
                hue += 1.0f;
            }
        }
        return {hue, highest > 0.0f ? delta / highest : 0.0f, highest};
    }

    Color ColorWheel::getColor() const { return fromHSV(hue, saturation, brightness, alpha); }

    void ColorWheel::setColor(const Color &color) {
        const auto previous = getColor();
        const auto hsv = toHSV(color);
        hue = static_cast<float>(hsv.hue);
        saturation = static_cast<float>(hsv.saturation);
        brightness = static_cast<float>(hsv.brightness);
        alpha = std::clamp(static_cast<float>(color.a), 0.0f, 1.0f);
        notifyColorChange(previous);
    }

    void ColorWheel::setHueSaturation(
        const float hue,
        const float saturation) {
        const auto previous = getColor();
        this->hue = std::clamp(hue, 0.0f, 1.0f);
        this->saturation = std::clamp(saturation, 0.0f, 1.0f);
        notifyColorChange(previous);
    }

    void ColorWheel::setBrightness(const float brightness) {
        const auto previous = getColor();
        this->brightness = std::clamp(brightness, 0.0f, 1.0f);
        notifyColorChange(previous);
    }

    void ColorWheel::setAlpha(const float alpha) {
        const auto previous = getColor();
        this->alpha = std::clamp(alpha, 0.0f, 1.0f);
        notifyColorChange(previous);
    }

    void ColorWheel::notifyColorChange(const Color &previous) {
        const auto color = getColor();
        if ((static_cast<float>(previous.r) == static_cast<float>(color.r)) &&
            (static_cast<float>(previous.g) == static_cast<float>(color.g)) &&
            (static_cast<float>(previous.b) == static_cast<float>(color.b)) &&
            (static_cast<float>(previous.a) == static_cast<float>(color.a))) {
            return;
        }
        refresh();
        ctx().events.push(UIEvent::OnColorChange, {.color = color, .previous = previous}, id);
    }

    Color ColorWheel::displayedColorAt(
        const float hue,
        const float saturation) const {
        const auto color = fromHSV(hue, saturation, brightness, 1.0f);
        return previewTransform ? previewTransform(color) : color;
    }

    void ColorWheel::setPreviewTransform(const Transform &transform) {
        previewTransform = transform;
        refresh();
    }

    void ColorWheel::setSegments(const uint32 segments) {
        if (this->segments == segments) {
            return;
        }
        this->segments = segments;
        refresh();
    }

    void ColorWheel::setRings(const uint32 rings) {
        if (this->rings == rings) {
            return;
        }
        this->rings = rings;
        refresh();
    }

    void ColorWheel::setCursorRadius(const float radius) {
        if (cursorRadius == radius) {
            return;
        }
        cursorRadius = radius;
        refresh();
    }

    void ColorWheel::setCursorBorder(const float width) {
        if (cursorBorder == width) {
            return;
        }
        cursorBorder = width;
        refresh();
    }

    Point2D ColorWheel::getCenter() const {
        const auto &rect = getRect();
        return {rect.x + rect.width / 2.0f, rect.y + rect.height / 2.0f};
    }

    float ColorWheel::getRadius() const {
        const auto &rect = getRect();
        return std::min(rect.height, rect.width * getAspectRatio()) / 2.0f;
    }

    void ColorWheel::selectAt(
        const float x,
        const float y) {
        const auto radius = getRadius();
        if (radius <= 0.0f) {
            return;
        }
        const auto center = getCenter();
        const auto dx = (x - static_cast<float>(center.x)) * getAspectRatio();
        const auto dy = y - static_cast<float>(center.y);
        const auto distance = std::sqrt(dx * dx + dy * dy);
        const auto angle = std::atan2(dy, dx) / TWO_PI;
        setHueSaturation(angle < 0.0f ? angle + 1.0f : angle, std::min(distance / radius, 1.0f));
    }

    bool ColorWheel::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        const auto consumed = Widget::eventMouseDown(button, x, y);
        if (!isEnabled() || !isVisible() || !getRect().contains(x, y)) {
            return consumed;
        }
        const auto radius = getRadius();
        const auto center = getCenter();
        const auto dx = (x - static_cast<float>(center.x)) * getAspectRatio();
        const auto dy = y - static_cast<float>(center.y);
        if (std::sqrt(dx * dx + dy * dy) > radius) {
            return consumed;
        }
        dragging = true;
        selectAt(x, y);
        return true;
    }

    bool ColorWheel::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        dragging = false;
        return Widget::eventMouseUp(button, x, y);
    }

    bool ColorWheel::eventMouseMove(
        const uint32 buttonsState,
        const float x,
        const float y) {
        if (dragging) {
            selectAt(x, y);
            return true;
        }
        return Widget::eventMouseMove(buttonsState, x, y);
    }

}
