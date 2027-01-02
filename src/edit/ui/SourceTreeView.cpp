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

module etabli.edit.ui.source_tree_view;

import etabli.context;
import etabli.edit.events;
import etabli.edit.sources.editor_font;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.arrow;
import etabli.ui.box;
import etabli.ui.text;

using namespace etabli::ui;

namespace etabli::edit {

    SourceTreeView::SourceTreeView(
        const Theme &theme,
        const Preferences &preferences)
        : theme{theme},
          preferences{preferences} {}

    void SourceTreeView::eventAttach() {
        TreeView::eventAttach();
        setFont(loadEditorFont());
        updateSettings(preferences.getSourceTreeSettings());
        subscribe(SOURCE_TREE_SETTINGS_CHANGED, [this](const auto &event) { updateSettings(event.payload); });
    }

    bool SourceTreeView::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::left && isEnabled() && isVisible() && getBox()->getRect().contains(x, y)) {
            if (const auto row = getItemAt(x, y);
                row && !(row->handle && row->handle->isVisible() && row->handle->getRect().contains(x, y))) {
                const auto &symbol = std::any_cast<const SymbolRow &>(row->getUserData());
                ctx().events.pushFrom(getNativeWindow().id, NAVIGATE_SOURCE, {path, symbol.line, symbol.utf16Column});
                return true;
            }
        }
        return TreeView::eventMouseDown(button, x, y);
    }

    void SourceTreeView::setSymbols(
        const std::filesystem::path &sourcePath,
        const std::vector<DocumentSymbol> &symbols) {
        if (path == sourcePath && symbols == documentSymbols) {
            return;
        }
        path = sourcePath;
        documentSymbols = symbols;
        rebuild();
    }

    Color SourceTreeView::getCategoryColor(const SymbolCategoryStyle &style) const {
        return theme.SYMBOL_COLORS.at(style.colorKey);
    }

    bool SourceTreeView::showsCategory(const SymbolCategory category) const {
        return !settings.hiddenCategories.contains(category);
    }

    void SourceTreeView::toggleCategory(const SymbolCategory category) {
        auto updated = settings;
        if (!updated.hiddenCategories.erase(category)) {
            updated.hiddenCategories.insert(category);
        }
        saveSettings(updated);
    }

    void SourceTreeView::setDisplayDetails(const bool display) {
        auto updated = settings;
        updated.displayDetails = display;
        saveSettings(updated);
    }

    void SourceTreeView::setSortOrder(const SymbolSort sort) {
        auto updated = settings;
        updated.sortOrder = sort;
        saveSettings(updated);
    }

    void SourceTreeView::saveSettings(const SourceTreeSettings &updated) {
        if (settings != updated) {
            updateSettings(updated);
            preferences.setSourceTreeSettings(updated);
        }
    }

    void SourceTreeView::updateSettings(const SourceTreeSettings &updated) {
        if (settings == updated) {
            return;
        }
        const auto rebuildRows = settings.sortOrder != updated.sortOrder ||
                                 settings.displayDetails != updated.displayDetails;
        settings = updated;
        if (rebuildRows) {
            rebuild();
        } else {
            applyCategoryFilter();
        }
    }

    SymbolCategory SourceTreeView::categoryOf(const SymbolKind kind) {
        using enum SymbolKind;
        switch (kind) {
        case FILE:
        case MODULE:
        case NAMESPACE:
        case PACKAGE:
            return SymbolCategory::NAMESPACE;
        case CLASS:
        case INTERFACE:
        case ENUM:
        case STRUCT:
        case TYPE_PARAMETER:
            return SymbolCategory::TYPE;
        case METHOD:
        case CONSTRUCTOR:
        case FUNCTION:
        case OPERATOR:
            return SymbolCategory::FUNCTION;
        case PROPERTY:
        case FIELD:
        case VARIABLE:
            return SymbolCategory::VARIABLE;
        case CONSTANT:
        case ENUM_MEMBER:
            return SymbolCategory::CONSTANT;
        case EVENT:
            return SymbolCategory::EVENT;
        default:
            return SymbolCategory::VALUE;
        }
    }

    void SourceTreeView::rebuild() {
        updateItems([this] {
            removeFilter();
            removeAllItems();
            addSymbols(documentSymbols);
            expandAll(true);
            applyCategoryFilter();
        });
    }

    void SourceTreeView::applyCategoryFilter() {
        if (settings.hiddenCategories.empty()) {
            removeFilter();
            return;
        }
        setFilter([this](const Item &item) {
            return showsCategory(std::any_cast<const SymbolRow &>(item.getUserData()).category);
        });
    }

    void SourceTreeView::addSymbols(
        const std::vector<DocumentSymbol> &symbols,
        const std::shared_ptr<Item> &parent) {
        std::vector<const DocumentSymbol *> ordered;
        ordered.reserve(symbols.size());
        for (const auto &symbol : symbols) {
            ordered.push_back(&symbol);
        }
        if (settings.sortOrder == SymbolSort::ALPHABETICAL) {
            std::stable_sort(ordered.begin(), ordered.end(), [](const auto *a, const auto *b) {
                return std::ranges::lexicographical_compare(
                    a->name,
                    b->name,
                    [](const unsigned char left, const unsigned char right) {
                        return std::tolower(left) < std::tolower(right);
                    });
            });
        }

        for (const auto *symbol : ordered) {
            const auto category = categoryOf(symbol->kind);
            const auto content = std::make_shared<Widget>();
            content->setDrawBackground(false);
            const auto row = parent ? addItem(parent, content) : addItem(content);
            row->setUserData(SymbolRow{category, symbol->line, symbol->column});
            const auto label = content->create<Text>(
                Alignment::LEFTCENTER,
                settings.displayDetails && !symbol->detail.empty() ? symbol->name + "   " + symbol->detail
                                                                   : symbol->name);
            const auto style = std::ranges::find(SYMBOL_CATEGORY_STYLES, category, &SymbolCategoryStyle::category);
            label->setTextColor(getCategoryColor(*style));
            const auto height = label->getHeight();
            row->setHeight(height);
            content->setSize(VECTOR_2D_SCREEN_SIZE, height);
            if (!symbol->children.empty()) {
                addSymbols(symbol->children, row);
            }
        }
    }
}
