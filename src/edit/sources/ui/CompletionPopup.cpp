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

module etabli.edit.sources.completion_popup;

import etabli.edit.sources.editor_font;

namespace etabli::edit {

    using namespace etabli::ui;

    void CompletionPopup::showItems(const float width,
                                    const float lineHeight,
                                    const float fontScale,
                                    const std::vector<CompletionItem> &items) {
        this->lineHeight = lineHeight;
        this->items = items;
        setPadding(0.0f);
        setEnabled(false);
        list = create<ListBox>(Alignment::FILL);
        list->setPadding(0.0f);
        list->setTabStop(false);
        list->setResources("style=LOWERED", "", "");

        constexpr auto maxVisibleRows = std::size_t{8};
        const auto height = static_cast<float>(std::min(items.size(), maxVisibleRows)) * (lineHeight + 1.0f);
        hangFromAnchor(width, height);
        for (const auto &item : items) {
            const auto label = std::make_shared<Text>(item.label);
            label->setFont(loadEditorFont());
            label->setFontScale(fontScale);
            list->addItem(label);
            label->setHeight(lineHeight);
        }
        if (!items.empty()) {
            list->select(0);
        }
    }

    void CompletionPopup::moveSelection(const int delta) const {
        if (!list || items.empty()) {
            return;
        }
        const auto selected = list->getSelectedIndex();
        const auto next = std::clamp(selected + delta, 0, list->getCount() - 1);
        if (next == selected) {
            return;
        }
        list->select(next);

        const auto scroll = list->getVScrollBar();
        const auto rowHeight = lineHeight + 1.0f;
        const auto top = static_cast<float>(next) * rowHeight;
        const auto offset = scroll->getValue();
        const auto height = list->getHeight();
        if (top < offset) {
            scroll->setValue(top);
        } else if (top + rowHeight > offset + height) {
            scroll->setValue(top + rowHeight - height);
        }
    }

    std::optional<CompletionItem> CompletionPopup::takeSelectedItem() {
        if (!list) {
            return std::nullopt;
        }
        const auto selected = list->getSelectedIndex();
        if (selected < 0 || static_cast<std::size_t>(selected) >= items.size()) {
            return std::nullopt;
        }
        return std::move(items[static_cast<std::size_t>(selected)]);
    }

}
