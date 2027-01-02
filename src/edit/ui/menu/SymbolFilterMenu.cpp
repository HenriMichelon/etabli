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

module etabli.edit.ui.menu.symbol_filter;

import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.event;
import etabli.ui.menu;
import etabli.ui.text;

using namespace etabli::ui;

namespace etabli::edit {

    SymbolFilterMenu::SymbolFilterMenu(
        const float x,
        const float y,
        const std::shared_ptr<SourceTreeView> &view)
        : Popup{
              x,
              y},
          view{view} {}

    void SymbolFilterMenu::eventAttach() {
        Popup::eventAttach();
        setConsumeMouseEvent(true);
        const auto source = view.lock();
        if (!source) {
            return;
        }

        const auto menu = create<MenuBox>(Alignment::FILL);
        menu->setResources();
        std::array<std::shared_ptr<CheckBox>, SYMBOL_CATEGORY_STYLES.size()> checks;
        for (std::size_t i = 0; i < checks.size(); ++i) {
            const auto &style = SYMBOL_CATEGORY_STYLES[i];
            const auto check = std::make_shared<CheckBox>();
            const auto index = menu->addItem(_T(style.label), "", "", "", check);
            check->setState(source->showsCategory(style.category) ? CheckWidget::CHECK : CheckWidget::UNCHECK);
            menu->getItem(index)->setTextColor(source->getCategoryColor(style));
            checks[i] = check;
        }
        menu->addSeparator();
        const auto details = std::make_shared<CheckBox>();
        const auto detailsIndex = menu->addItem(_T("symbols_details"), "", "", "", details);
        details->setState(source->showsDetails() ? CheckWidget::CHECK : CheckWidget::UNCHECK);
        hangFromAnchor(menu->getContentWidth() + getPadding() * 2, menu->getContentHeight() + getPadding() * 2);

        subscribe(UIEvent::OnSelectItem, menu->id, [this, checks, details, detailsIndex](const auto &event) {
            const auto source = view.lock();
            if (!source) {
                return;
            }
            const auto index = event.payload.index;
            if (index == detailsIndex) {
                source->setDisplayDetails(!source->showsDetails());
                details->setState(source->showsDetails() ? CheckWidget::CHECK : CheckWidget::UNCHECK);
            } else if (index >= 0 && static_cast<std::size_t>(index) < checks.size()) {
                const auto category = SYMBOL_CATEGORY_STYLES[index].category;
                source->toggleCategory(category);
                checks[index]->setState(source->showsCategory(category) ? CheckWidget::CHECK : CheckWidget::UNCHECK);
            }
        });
    }

}
