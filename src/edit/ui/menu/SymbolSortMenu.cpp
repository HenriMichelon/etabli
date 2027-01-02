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

module etabli.edit.ui.menu.symbol_sort;

import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.radio_button;
import etabli.ui.check_widget;
import etabli.ui.event;
import etabli.ui.menu;
import etabli.ui.text;

using namespace etabli::ui;

namespace etabli::edit {

    SymbolSortMenu::SymbolSortMenu(
        const float x,
        const float y,
        const std::shared_ptr<SourceTreeView> &view)
        : Popup{
              x,
              y},
          view{view} {}

    void SymbolSortMenu::eventAttach() {
        Popup::eventAttach();
        setConsumeMouseEvent(true);
        const auto source = view.lock();
        if (!source) {
            return;
        }

        const auto menu = create<MenuBox>(Alignment::FILL);
        menu->setResources();
        constexpr std::array orders{SymbolSort::CODE, SymbolSort::ALPHABETICAL};
        constexpr std::array labels{"symbols_sort_code", "symbols_sort_alpha"};
        std::array<std::shared_ptr<RadioButton>, orders.size()> radios;
        for (std::size_t i = 0; i < orders.size(); ++i) {
            const auto radio = std::make_shared<RadioButton>();
            menu->addItem(_T(labels[i]), "", "", "", radio);
            radio->setState(source->getSortOrder() == orders[i] ? CheckWidget::CHECK : CheckWidget::UNCHECK);
            radios[i] = radio;
        }
        hangFromAnchor(menu->getContentWidth() + getPadding() * 2, menu->getContentHeight() + getPadding() * 2);

        subscribe(UIEvent::OnSelectItem, menu->id, [this, radios, orders](const auto &event) {
            const auto source = view.lock();
            const auto index = event.payload.index;
            if (!source || index < 0 || static_cast<std::size_t>(index) >= orders.size()) {
                return;
            }
            source->setSortOrder(orders[index]);
            for (std::size_t i = 0; i < orders.size(); ++i) {
                radios[i]->setState(source->getSortOrder() == orders[i] ? CheckWidget::CHECK : CheckWidget::UNCHECK);
            }
        });
    }

}
