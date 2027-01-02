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

module etabli.ui.color_picker_button;

import std;
import etabli.utils;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;

namespace etabli::ui {

    ColorPickerButton::ColorPickerButton(
        const Color &color,
        const std::string &label)
        : Widget{COLORPICKERBUTTON},
          color{color},
          label{label} {}

    void ColorPickerButton::setResources(const std::string &resButton) {
        if (button != nullptr) {
            return;
        }
        this->resButton = resButton;
        button = create<Button>(buttonResource(), Alignment::LEFT);
        labelText = create<Text>(Alignment::LEFTCENTER, label);
        subscribe(UIEvent::OnClick, button->id, [this](const EventMessage<UIEventClick> &) { openDialog(); });
    }

    void ColorPickerButton::setColor(const Color &color) {
        const auto previous = this->color;
        if (static_cast<float>(previous.r) == static_cast<float>(color.r) &&
            static_cast<float>(previous.g) == static_cast<float>(color.g) &&
            static_cast<float>(previous.b) == static_cast<float>(color.b) &&
            static_cast<float>(previous.a) == static_cast<float>(color.a)) {
            return;
        }
        this->color = color;
        applyColor();
        ctx().events.push(UIEvent::OnColorChange, {.color = this->color, .previous = previous}, id);
    }

    void ColorPickerButton::setLabel(const std::string &label) {
        this->label = label;
        if (labelText != nullptr) {
            labelText->setText(label);
        }
    }

    void ColorPickerButton::setPreviewTransform(const ColorPicker::Transform &transform) {
        previewTransform = transform;
        applyColor();
    }

    void ColorPickerButton::setSwatchWidth(const float width) {
        if (swatchWidth == width) {
            return;
        }
        swatchWidth = width;
        applyColor();
    }

    std::string ColorPickerButton::buttonResource() const {
        return resButton + ";width=" + std::to_string(swatchWidth / getAspectRatio()) +
               ";color=" + to_string(previewTransform ? previewTransform(color) : color);
    }

    void ColorPickerButton::applyColor() const {
        if (button == nullptr) {
            return;
        }
        getStyle().addResource(*button, buttonResource());
    }

    void ColorPickerButton::openDialog() {
        const auto &modal = std::make_shared<ColorModalDialog>(
            dialog.title,
            dialog.buttons,
            color,
            [this](const Color &selected) { setColor(selected); },
            dialog.width,
            dialog.rowHeight,
            dialog.footerHeight,
            dialog.resource);
        modal->setPreviewTransform(previewTransform);
        if (dialog.onOpen) {
            dialog.onOpen(*modal);
        }
        modal->add(*this);
        modal->show();
    }

}
