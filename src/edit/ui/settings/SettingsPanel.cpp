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

module etabli.edit.ui.settings.panel;
import std;
import etabli.edit.ui.theme;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.modal_dialog;
import etabli.ui.dialog_box;
import etabli.ui.tree_view;
import etabli.ui.selection;
import etabli.window_event;
namespace etabli::edit {
    SettingsPanel::SettingsPanel(const std::string &title)
        : ui::ModalDialog{
              title,
              {},
              Theme::SETTINGS_WIDTH,
              Theme::SETTINGS_HEIGHT} {
        setCloseButtonVisible(true);
    }
    void SettingsPanel::onAttach() {
        auto &content = getDialog().getContent();
        categories = content.create<ui::TreeView>(
            "width=" + std::to_string(Theme::SETTINGS_CATEGORIES_WIDTH),
            ui::Alignment::LEFT);
        categories->setSelectionMode(ui::SelectionMode::SINGLE);
        pages = content.create<ui::Widget>(ui::Alignment::FILL);
        pages->setPadding(Theme::SETTINGS_PADDING);
        pages->skipInvisibleChildren(true);
        addCategories();
        categories->expandAll();
        if (!entries.empty()) {
            categories->select(entries.front().first, true, false);
            entries.front().second->setVisible(true);
        }
        subscribe(ui::UIEvent::OnSelectItem, categories->id, [this](const auto &) {
            const auto selected = categories->getSelectedItem();
            for (const auto &[item, page] : entries) {
                page->setVisible(item == selected);
            }
        });
    }
    bool SettingsPanel::onKeyDown(const KeyCode key) {
        if (key == KeyCode::escape) {
            close();
            return true;
        }
        return false;
    }

    std::shared_ptr<ui::TreeView::Item> SettingsPanel::addCategory(
        const std::string &label,
        const std::shared_ptr<ui::Widget> &page,
        const std::shared_ptr<ui::TreeView::Item> &parent) {
        const auto text = std::make_shared<ui::Text>(label);
        const auto item = parent ? categories->addItem(parent, text) : categories->addItem(text);
        page->setVisible(false);
        pages->add(page, ui::Alignment::FILL);
        entries.emplace_back(item, page);
        return item;
    }
}
