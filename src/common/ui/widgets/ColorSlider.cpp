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

module etabli.ui.color_slider;

import std;
import etabli.ui.alignment;

namespace etabli::ui {

    ColorSlider::ColorSlider(
        const Type type,
        const float min,
        const float max,
        const float value,
        const float step)
        : Slider{
              COLORSLIDER,
              type,
              min,
              max,
              value,
              step},
          colors{
              {0.0f,
               0.0f,
               0.0f,
               1.0f},
              {1.0f,
               1.0f,
               1.0f,
               1.0f}} {
        setGripSize(DEFAULT_ARROW_SIZE);
    }

    void ColorSlider::setResources(const std::string &resArrow) {
        if (arrow != nullptr) {
            return;
        }
        arrow = create<Arrow>(
            resArrow,
            Alignment::NONE,
            getSliderType() == HORIZONTAL ? Arrow::UP : Arrow::RIGHT,
            true);
        grip = arrow;
        update();
    }

    void ColorSlider::setColors(const std::vector<Color> &colors) {
        this->colors = colors;
        refresh();
    }

    void ColorSlider::setSteps(const uint32 steps) {
        if (this->steps == steps) {
            return;
        }
        this->steps = steps;
        refresh();
    }

    Color ColorSlider::colorAt(const float ratio) const {
        if (colors.empty()) {
            return {0.0f, 0.0f, 0.0f, 1.0f};
        }
        if (colors.size() == 1) {
            return colors.front();
        }
        const auto position = std::clamp(ratio, 0.0f, 1.0f) * static_cast<float>(colors.size() - 1);
        const auto index = std::min(static_cast<std::size_t>(position), colors.size() - 2);
        const auto &from = colors[index];
        const auto &to = colors[index + 1];
        const auto factor = position - static_cast<float>(index);
        return {
            std::lerp(from.r, to.r, factor),
            std::lerp(from.g, to.g, factor),
            std::lerp(from.b, to.b, factor),
            std::lerp(from.a, to.a, factor)};
    }

    void ColorSlider::update() {
        if (arrow == nullptr) {
            return;
        }
        const auto &rect = getRect();
        const auto aspectRatio = getAspectRatio();
        const auto min = getMin();
        const auto max = getMax();
        const auto ratio = max > min ? std::clamp((getValue() - min) / (max - min), 0.0f, 1.0f) : 0.0f;
        if (getSliderType() == HORIZONTAL) {
            const auto height = std::min(rect.height, getGripSize());
            const auto width = std::min(rect.width, height / aspectRatio);
            trackRect = {rect.x, rect.y + height, rect.width, std::max(0.0f, rect.height - height)};
            arrow->setSize(width, height);
            arrow->setPos(rect.x + EDGE_MARGIN / 2.0f + ratio * travel(rect.width, width), rect.y);
        } else {
            const auto width = std::min(rect.width, getGripSize() / aspectRatio);
            const auto height = std::min(rect.height, width * aspectRatio);
            trackRect = {rect.x + width, rect.y, std::max(0.0f, rect.width - width), rect.height};
            arrow->setSize(width, height);
            arrow->setPos(rect.x, rect.y + EDGE_MARGIN / 2.0f + ratio * travel(rect.height, height));
        }
        arrow->refresh();
        refresh();
    }

}
