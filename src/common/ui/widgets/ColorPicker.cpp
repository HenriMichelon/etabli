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

module etabli.ui.color_selector;

import std;
import etabli.geometry_2d;
import etabli.types;
import etabli.utils;
import etabli.ui.core;
import etabli.ui.event;

namespace etabli::ui {

    ColorPicker::ColorPicker(const Color &color)
        : Widget{COLORPICKER},
          color{quantize(color)} {
        drawBackground = false;
    }

    void ColorPicker::setResources(const std::string &resPreview) {
        if (preview != nullptr) {
            return;
        }
        this->resPreview = resPreview;
        wheelRow = create<Widget>(wheelResource(), Alignment::TOP);
        brightnessSlider = wheelRow->create<VColorSlider>(
            brightnessResource(),
            Alignment::RIGHT,
            0.0f,
            MAX_VALUE,
            MAX_VALUE,
            1.0f);
        wheel = wheelRow->create<ColorWheel>(Alignment::FILL);
        wheel->setPreviewTransform(previewTransform);
        subscribe(UIEvent::OnColorChange, wheel->id, [this](const EventMessage<UIEventColor> &event) {
            setColor(event.payload.color);
        });
        subscribe(UIEvent::OnValueChange, brightnessSlider->id, [this](const EventMessage<UIEventValue> &event) {
            onBrightnessChange(event.payload.value);
        });
        preview = create<Box>(previewResource(), Alignment::TOP);
        footer = create<Widget>(footerResource(), Alignment::BOTTOM);
        tabBar = create<TabBar>(tabResource(), Alignment::TOP);
        for (const auto &label : modeLabels) {
            tabBar->addTab(label);
        }
        tabBar->select(mode);
        subscribe(UIEvent::OnSelectItem, tabBar->id, [this](const EventMessage<UIEventItem> &event) {
            setMode(static_cast<Mode>(event.payload.index));
        });
        for (auto index = 0u; index < COMPONENTS; ++index) {
            auto &row = rows[index];
            row.widget = create<Widget>(boxResource(0.0f), Alignment::TOP);
            const auto &labelBox = row.widget->create<Widget>(boxResource(labelWidth), Alignment::LEFT);
            row.label = labelBox->create<Text>(Alignment::LEFTCENTER, LABELS[mode][index]);
            row.value = row.widget->create<SpinBox>(
                boxResource(valueWidth),
                Alignment::RIGHT,
                0.0f,
                MAX_VALUE,
                componentOf(color, index) * MAX_VALUE,
                1.0f);
            row.slider = row.widget->create<HColorSlider>(
                Alignment::FILL,
                0.0f,
                MAX_VALUE,
                componentOf(color, index) * MAX_VALUE,
                1.0f);
            subscribe(UIEvent::OnValueChange, row.slider->id, [this, index](const EventMessage<UIEventValue> &event) {
                onComponentChange(index, event.payload.value);
            });
            subscribe(UIEvent::OnValueChange, row.value->id, [this, index](const EventMessage<UIEventValue> &event) {
                onComponentChange(index, event.payload.value);
            });
        }
        updateWidgets();
    }

    void ColorPicker::setColor(const Color &color) {
        const auto previous = this->color;
        const auto quantized = quantize(color);
        if (equals(previous, quantized)) {
            return;
        }
        this->color = quantized;
        updateWidgets();
        ctx().events.push(UIEvent::OnColorChange, {.color = this->color, .previous = previous}, id);
    }

    void ColorPicker::onComponentChange(
        const uint32 index,
        const float value) {
        setColor(colorWith(index, std::round(value)));
    }

    void ColorPicker::setPreviewTransform(const Transform &transform) {
        previewTransform = transform;
        applyPreviewColor();
        updateGradients();
        if (wheel != nullptr) {
            wheel->setPreviewTransform(transform);
        }
    }

    void ColorPicker::setWheelHeight(const float height) {
        if (wheelHeight == height) {
            return;
        }
        wheelHeight = height;
        updateSizes();
    }

    void ColorPicker::setPreviewHeight(const float height) {
        if (previewHeight == height) {
            return;
        }
        previewHeight = height;
        updateSizes();
    }

    void ColorPicker::setRowHeight(const float height) {
        if (rowHeight == height) {
            return;
        }
        rowHeight = height;
        updateSizes();
    }

    void ColorPicker::setLabelWidth(const float width) {
        if (labelWidth == width) {
            return;
        }
        labelWidth = width;
        updateSizes();
    }

    void ColorPicker::setValueWidth(const float width) {
        if (valueWidth == width) {
            return;
        }
        valueWidth = width;
        updateSizes();
    }

    float ColorPicker::getAutoHeight() const {
        const auto stacked = [this](const float height) { return height + getPadding() * 2 + 1; };
        return (getVBorder() + getPadding()) * 2 + stacked(previewHeight) + stacked(wheelHeight) + stacked(tabHeight) +
               stacked(rowsHeight()) + stacked(footerHeight);
    }

    Color ColorPicker::displayed(const Color &color) const {
        return previewTransform ? previewTransform(color) : color;
    }

    std::string ColorPicker::wheelResource() const { return "height=" + std::to_string(wheelHeight); }

    void ColorPicker::setMode(const Mode mode) {
        if (this->mode == mode) {
            return;
        }
        this->mode = mode;
        if (tabBar != nullptr) {
            tabBar->select(mode);
        }
        for (auto index = 0u; index < COMPONENTS; ++index) {
            if (rows[index].label != nullptr) {
                rows[index].label->setText(LABELS[mode][index]);
            }
        }
        updateWidgets();
    }

    void ColorPicker::setModeLabels(
        const std::array<
            std::string,
            MODES> &labels) {
        modeLabels = labels;
        if (tabBar == nullptr) {
            return;
        }
        for (auto index = 0u; index < MODES; ++index) {
            tabBar->getTab(static_cast<int32>(index))->setText(modeLabels[index]);
        }
        refresh();
    }

    void ColorPicker::setFooterHeight(const float height) {
        if (footerHeight == height) {
            return;
        }
        footerHeight = height;
        updateSizes();
    }

    void ColorPicker::setTabHeight(const float height) {
        if (tabHeight == height) {
            return;
        }
        tabHeight = height;
        updateSizes();
    }

    float ColorPicker::toLinear(const float value) {
        return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
    }

    float ColorPicker::fromLinear(const float value) {
        return value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
    }

    float ColorPicker::maxOf(const uint32 index) const {
        return ((mode == HSV) && (index == RED)) ? MAX_HUE : MAX_VALUE;
    }

    float ColorPicker::valueOf(const uint32 index) const {
        if (index == ALPHA) {
            return std::round(componentOf(color, ALPHA) * MAX_VALUE);
        }
        switch (mode) {
        case HSV:
            switch (index) {
            case RED:
                return std::round(wheel->getHue() * MAX_HUE);
            case GREEN:
                return std::round(wheel->getSaturation() * MAX_VALUE);
            default:
                return std::round(wheel->getBrightness() * MAX_VALUE);
            }
        case LINEAR:
            return std::round(toLinear(componentOf(color, index)) * MAX_VALUE);
        default:
            return std::round(componentOf(color, index) * MAX_VALUE);
        }
    }

    Color ColorPicker::colorWith(
        const uint32 index,
        const float value) const {
        auto updated = color;
        if (index == ALPHA) {
            setComponentOf(updated, ALPHA, value / MAX_VALUE);
            return updated;
        }
        switch (mode) {
        case HSV: {
            auto hue = wheel->getHue();
            auto saturation = wheel->getSaturation();
            auto brightness = wheel->getBrightness();
            switch (index) {
            case RED:
                hue = value / MAX_HUE;
                break;
            case GREEN:
                saturation = value / MAX_VALUE;
                break;
            default:
                brightness = value / MAX_VALUE;
                break;
            }
            return ColorWheel::fromHSV(hue, saturation, brightness, componentOf(color, ALPHA));
        }
        case LINEAR:
            setComponentOf(updated, index, fromLinear(value / MAX_VALUE));
            return updated;
        default:
            setComponentOf(updated, index, value / MAX_VALUE);
            return updated;
        }
    }

    std::string ColorPicker::tabResource() const { return "height=" + std::to_string(tabHeight); }

    float ColorPicker::rowsHeight() const {
        return static_cast<float>(COMPONENTS) * (rowHeight + getPadding() * 2.0f + 1.0f);
    }

    std::string ColorPicker::footerResource() const { return "height=" + std::to_string(footerHeight); }

    std::string ColorPicker::brightnessResource() const {
        return "width=" + std::to_string(brightnessWidth / getAspectRatio());
    }

    std::string ColorPicker::previewResource() const {
        return resPreview + ";height=" + std::to_string(previewHeight) + ";color=" + to_string(displayed(color));
    }

    std::string ColorPicker::boxResource(const float width) const {
        return (width > 0.0f ? "width=" + std::to_string(width / getAspectRatio()) + ";" : "") +
               "height=" + std::to_string(rowHeight);
    }

    void ColorPicker::applyPreviewColor() const {
        if (preview == nullptr) {
            return;
        }
        getStyle().addResource(*preview, previewResource());
    }

    void ColorPicker::updateGradients() const {
        if (preview == nullptr) {
            return;
        }
        for (auto index = 0u; index < COMPONENTS; ++index) {
            if (index == ALPHA) {
                auto from = color;
                auto to = color;
                setComponentOf(from, ALPHA, 0.0f);
                setComponentOf(to, ALPHA, 1.0f);
                rows[index].slider->setColors({displayed(from), displayed(to)});
                continue;
            }
            if (mode == HSV) {
                const auto saturation = wheel->getSaturation();
                const auto brightness = wheel->getBrightness();
                if (index == RED) {
                    auto stops = std::vector<Color>{};
                    for (auto stop = 0u; stop <= HUE_STOPS; ++stop) {
                        stops.push_back(displayed(
                            ColorWheel::fromHSV(
                                static_cast<float>(stop) / static_cast<float>(HUE_STOPS),
                                saturation,
                                brightness)));
                    }
                    rows[index].slider->setColors(stops);
                } else if (index == GREEN) {
                    rows[index].slider->setColors(
                        {displayed(ColorWheel::fromHSV(wheel->getHue(), 0.0f, brightness)),
                         displayed(ColorWheel::fromHSV(wheel->getHue(), 1.0f, brightness))});
                } else {
                    rows[index].slider->setColors(
                        {displayed({0.0f, 0.0f, 0.0f, 1.0f}),
                         displayed(ColorWheel::fromHSV(wheel->getHue(), saturation, 1.0f))});
                }
                continue;
            }
            auto from = color;
            auto to = color;
            setComponentOf(from, ALPHA, 1.0f);
            setComponentOf(to, ALPHA, 1.0f);
            setComponentOf(from, index, 0.0f);
            setComponentOf(to, index, 1.0f);
            rows[index].slider->setColors({displayed(from), displayed(to)});
        }
    }

    void ColorPicker::updateWheel() const {
        if (wheel == nullptr) {
            return;
        }
        if (!equals(quantize(wheel->getColor()), color)) {
            const auto hsv = ColorWheel::toHSV(color);
            wheel->setHueSaturation(
                hsv.saturation > 0.0f ? hsv.hue : wheel->getHue(),
                hsv.brightness > 0.0f ? hsv.saturation : wheel->getSaturation());
            wheel->setBrightness(hsv.brightness);
            wheel->setAlpha(componentOf(color, ALPHA));
        }
        brightnessSlider->setColors(
            {displayed({0.0f, 0.0f, 0.0f, 1.0f}),
             displayed(ColorWheel::fromHSV(wheel->getHue(), wheel->getSaturation(), 1.0f))});
        brightnessSlider->setValue(std::round(wheel->getBrightness() * MAX_VALUE));
    }

    void ColorPicker::onBrightnessChange(const float value) {
        if (wheel == nullptr) {
            return;
        }
        setColor(
            ColorWheel::fromHSV(
                wheel->getHue(),
                wheel->getSaturation(),
                std::round(value) / MAX_VALUE,
                componentOf(color, ALPHA)));
    }

    void ColorPicker::setBrightnessWidth(const float width) {
        if (brightnessWidth == width) {
            return;
        }
        brightnessWidth = width;
        updateSizes();
    }

    void ColorPicker::updateWidgets() const {
        if (preview == nullptr) {
            return;
        }
        applyPreviewColor();
        updateGradients();
        updateWheel();
        for (auto index = 0u; index < COMPONENTS; ++index) {
            const auto &row = rows[index];
            const auto maximum = maxOf(index);
            if (row.slider->getMax() != maximum) {
                row.slider->setMax(maximum);
                row.value->setMax(maximum);
            }
            const auto value = valueOf(index);
            row.slider->setValue(value);
            row.value->setValue(value);
        }
    }

    void ColorPicker::updateSizes() {
        if (preview == nullptr) {
            return;
        }
        applyPreviewColor();
        auto &style = getStyle();
        style.addResource(*wheelRow, wheelResource());
        style.addResource(*brightnessSlider, brightnessResource());
        style.addResource(*tabBar, tabResource());
        style.addResource(*footer, footerResource());
        for (auto index = 0u; index < COMPONENTS; ++index) {
            const auto &row = rows[index];
            style.addResource(*row.widget, boxResource(0.0f));
            style.addResource(*row.label->getParent(), boxResource(labelWidth));
            style.addResource(*row.value, boxResource(valueWidth));
        }
        refresh();
    }

    float ColorPicker::componentOf(
        const Color &color,
        const uint32 index) {
        switch (index) {
        case RED:
            return color.r;
        case GREEN:
            return color.g;
        case BLUE:
            return color.b;
        default:
            return color.a;
        }
    }

    void ColorPicker::setComponentOf(
        Color &color,
        const uint32 index,
        const float value) {
        switch (index) {
        case RED:
            color.r = value;
            break;
        case GREEN:
            color.g = value;
            break;
        case BLUE:
            color.b = value;
            break;
        default:
            color.a = value;
            break;
        }
    }

    Color ColorPicker::quantize(const Color &color) {
        auto quantized = Color{0, 0, 0, 0};
        for (auto index = 0u; index < COMPONENTS; ++index) {
            const auto value = std::clamp(componentOf(color, index), 0.0f, 1.0f);
            setComponentOf(quantized, index, std::round(value * MAX_VALUE) / MAX_VALUE);
        }
        return quantized;
    }

    bool ColorPicker::equals(
        const Color &a,
        const Color &b) {
        for (auto index = 0u; index < COMPONENTS; ++index) {
            if (componentOf(a, index) != componentOf(b, index)) {
                return false;
            }
        }
        return true;
    }

}
