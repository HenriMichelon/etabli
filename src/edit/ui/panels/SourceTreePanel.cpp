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
        const auto bar = create<Widget>(Alignment::TOP);
        const Widgets widgets{theme};
        const auto addButton = [&](const char *icon, const char *hint) {
            const auto button = widgets.addIconButton(*bar, icon, Alignment::LEFTCENTER);
            tooltips.add(button, _T(hint), true);
            return button;
        };
        const auto collapse = addButton("collapse-all.svg", "hint_collapse_all");
        const auto expand = addButton("expand-all.svg", "hint_expand_all");
        const auto sort = addButton("sort.svg", "hint_sort_symbols");
        const auto filter = addButton("funnel.svg", "hint_filter_symbols");
        bar->setSize(0.0f, collapse->getRequestedHeight());
        view = create<SourceTreeView>(Alignment::FILL, theme, preferences);

        subscribe(UIEvent::OnClick, collapse->id, [this](const auto &) { view->expandAll(false); });
        subscribe(UIEvent::OnClick, expand->id, [this](const auto &) { view->expandAll(true); });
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
