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

module etabli.edit.ui.panel.source_tree;

import etabli.edit.events;
import etabli.edit.ui.menu.symbol_filter;
import etabli.edit.ui.menu.symbol_sort;
import etabli.edit.ui.widgets;
import etabli.locale;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.event;

using namespace etabli::ui;

namespace etabli::edit {
    SourceTreePanel::SourceTreePanel(
        const Theme &theme,
        const Preferences &preferences,
        TooltipManager &tooltips)
        : theme{theme},
          preferences{preferences},
          tooltips{tooltips} {}

    void SourceTreePanel::eventAttach() {
        Widget::eventAttach();
        setPadding(0.0f);
        const Widgets widgets{theme};
        const auto bar = widgets.addPanelToolbar(*this, true);
        const auto addButton = [&](const char *icon, const char *hint) {
            const auto button = widgets.addIconButton(*bar, icon, Alignment::LEFTCENTER);
            tooltips.add(button, _T(hint), true);
            return button;
        };
        const auto sort = addButton("sort.svg", "hint_sort_symbols");
        const auto filter = addButton("funnel.svg", "hint_filter_symbols");
        view = create<SourceTreeView>(Alignment::FILL, theme, preferences);

        subscribe(SET_SOURCE_TREE_EXPANDED, id, [this](const auto &event) { view->expandAll(event.payload); });
        subscribe(UIEvent::OnClick, sort->id, [this, sort](const auto &) { toggleMenu(*sort, true); });
        subscribe(UIEvent::OnClick, filter->id, [this, filter](const auto &) { toggleMenu(*filter, false); });
        subscribe(ACTIVE_SOURCE_SYMBOLS_CHANGED, [this](const auto &event) {
            if (event.windowId == getNativeWindow().id) {
                if (view->getPath() != event.payload.path) {
                    closeMenu();
                }
                view->setSymbols(event.payload.path, event.payload.symbols);
            }
        });
    }

    void SourceTreePanel::onHide() { closeMenu(); }

    void SourceTreePanel::onDetach() {
        menu.reset();
        menuButtonId.reset();
        view.reset();
    }

    void SourceTreePanel::toggleMenu(
        const Button &button,
        const bool sort) {
        const auto wasOpen = menuButtonId == button.id;
        closeMenu();
        if (wasOpen) {
            return;
        }
        const auto &anchor = button.getRect();
        if (sort) {
            menu = addPopup(std::make_shared<SymbolSortMenu>(anchor.x, anchor.y, view));
        } else {
            menu = addPopup(std::make_shared<SymbolFilterMenu>(anchor.x, anchor.y, view));
        }
        menuButtonId = button.id;
    }

    void SourceTreePanel::closeMenu() {
        if (menu) {
            remove(menu);
            menu.reset();
            menuButtonId.reset();
        }
    }
}
