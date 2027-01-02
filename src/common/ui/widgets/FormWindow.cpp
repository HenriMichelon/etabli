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

module etabli.ui.form_window;

import std;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.text;

namespace etabli::ui {
    FormWindow::FormWindow(
        FloatingWindowConfiguration configuration,
        FloatingWindowStyle style,
        float margin)
        : FloatingWindow{
              std::move(configuration),
              std::move(style)},
          margin{margin} {}

    void FormWindow::onAttach() {
        FloatingWindow::onAttach();
        auto &content = getContent();
        content.setPadding(margin);
        form = content.create<Panel>(Alignment::FILL);
        form->setDrawBackground(false);
        form->setPadding(0.0f);
    }

    void FormWindow::onDetach() {
        form.reset();
        FloatingWindow::onDetach();
    }

    Panel &FormWindow::getForm() const { return *form; }

    std::shared_ptr<Panel> FormWindow::createFormRow(
        float height,
        Alignment alignment) {
        auto row = getForm().create<Panel>(std::format("height={}", height), alignment);
        row->setDrawBackground(false);
        return row;
    }

    std::shared_ptr<Panel> FormWindow::createLabeledFormRow(
        float height,
        float labelWidth,
        const std::string &label) {
        auto row = createFormRow(height);
        row->create<Text>(Alignment::LEFT, label)->setSize(labelWidth, height);
        return row;
    }

    FormActionButton FormWindow::createFormButton(
        Panel &row,
        float width,
        const std::string &label,
        std::function<void()> action,
        Alignment alignment) {
        auto button = row.create<Button>(std::format("width={}", width), alignment);
        auto caption = button->create<Text>(Alignment::CENTER, label);
        subscribe(UIEvent::OnClick, button->id, [action = std::move(action)](const auto &) { action(); });
        return {std::move(button), std::move(caption)};
    }
}
