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

module etabli.ui.color_modal_dialog;

import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.dialog_box;
import etabli.ui.event;

namespace etabli::ui {

    float ColorModalDialog::dialogHeight(
        const float rowHeight,
        const float footerHeight) {
        return DEFAULT_DECORATION_HEIGHT + ColorPicker::DEFAULT_PREVIEW_HEIGHT + ColorPicker::DEFAULT_WHEEL_HEIGHT +
               ColorPicker::DEFAULT_TAB_HEIGHT + static_cast<float>(ColorPicker::COMPONENTS) * (rowHeight + 1.0f) +
               footerHeight;
    }

    ColorModalDialog::ColorModalDialog(
        const std::string &title,
        const std::vector<std::string> &buttons,
        const Color &color,
        const ColorCallback &onSelect,
        const float width,
        const float rowHeight,
        const float footerHeight,
        const std::string &resource)
        : ModalDialog{
              title,
              buttons,
              width,
              dialogHeight(
                  rowHeight,
                  footerHeight),
              resource},
          color{color},
          onSelect{onSelect},
          rowHeight{rowHeight},
          footerHeight{footerHeight},
          resource{resource} {}

    const Color &ColorModalDialog::getColor() const { return selector == nullptr ? color : selector->getColor(); }

    void ColorModalDialog::setPreviewTransform(const ColorPicker::Transform &transform) {
        previewTransform = transform;
        if (selector != nullptr) {
            selector->setPreviewTransform(transform);
        }
    }

    void ColorModalDialog::onAttach() {
        ModalDialog::onAttach();
        auto &dialog = getDialog();
        dialog.setDefaultButton(SELECT_BUTTON);
        dialog.setCancelButton(CANCEL_BUTTON);
        selector = std::make_shared<ColorPicker>(color);
        selector->setRowHeight(rowHeight);
        selector->setFooterHeight(footerHeight);
        selector->setPreviewTransform(previewTransform);
        dialog.getContent().add(selector, Alignment::FILL, resource);
        subscribe(UIEvent::OnSelectItem, dialog.id, [this](const EventMessage<UIEventItem> &event) {
            const auto &item = event.payload;
            if ((item.index == SELECT_BUTTON) && onSelect) {
                onSelect(selector->getColor());
            }
            close();
        });
    }

}
