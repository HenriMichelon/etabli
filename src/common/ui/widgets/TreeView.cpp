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

module etabli.ui.tree_view;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.scroll_bar;

namespace etabli::ui {

    TreeView::Item::~Item() {
        item.reset();
        parentItem.reset();
        children.clear();
    }

    TreeView::TreeView(std::shared_ptr<VScrollBar> scrollBar)
        : Widget(TREEVIEW),
          innerHeight(0),
          itemsHeight(0),
          vScroll{std::move(scrollBar)} {
        allowFocus = true;
        consumeMouseEvent = true;
        redrawOnMouseMove = true;
    }

    TreeView::~TreeView() = default;

    void TreeView::setResources(
        const std::string &resBox,
        const std::string &resScroll,
        const std::string &resIndent,
        const std::string &resSelection,
        const std::string &resPointed) {
        if (box == nullptr) {
            if (!resIndent.empty()) {
                indentResource = resIndent;
            }
            selectionResource = resSelection;
            pointedResource = resPointed;
            box = std::make_shared<Box>();
            if (!vScroll) {
                vScroll = std::make_shared<VScrollBar>(0.0f, 0.0f);
                add(vScroll, Alignment::RIGHT, resScroll);
                vScroll->setTabStop(false);
                vScroll->setStep(2);
            }
            add(box, Alignment::FILL, resBox);
            box->setDrawBackground(false);
            box->skipInvisibleChildren(true);
            box->setPadding(1);
            box->_setScrollChildren(true);
            subscribe(UIEvent::OnValueChange, vScroll->id, [this](auto evt) { this->onVScrollChange(evt.payload); });
        }
    }

    void TreeView::removeAllItems() {
        if (box == nullptr) {
            return;
        }
        box->removeAll();
        items.clear();
        pointedItem.reset();
        anchorItem.reset();
        clickedItem.reset();
        itemsHeight = 0;
        if (updatingItems) return;
        computeSizes();
        box->setChildrenOffset(0.0f, 0.0f);
        resizeChildren();
        refresh();
    }

    bool TreeView::removeItem(std::shared_ptr<Item> item) {
        if (!box || !item || item->getParent() != box.get()) return false;

        closeContextMenu();
        const auto parent = item->getParentItem();
        auto &siblings = parent ? parent->children : items;
        siblings.remove(item);
        removeRows(item);
        refreshItems();
        return true;
    }

    void TreeView::updateItems(const std::function<void()> &update) {
        if (!box || updatingItems) {
            update();
            return;
        }

        const auto wasFreezed = box->isFreezed();
        updatingItems = true;
        box->setFreezed(true);
        try {
            update();
            applyFilter();
            itemsHeight = displayedItemsHeight(items);
            computeSizes();
            box->setChildrenOffset(0, vScroll->getValue());
        } catch (...) {
            updatingItems = false;
            box->setFreezed(wasFreezed);
            throw;
        }
        updatingItems = false;
        box->setFreezed(wasFreezed);
        box->resizeChildren();
        refresh();
    }

    void TreeView::refreshItems() {
        if (updatingItems) return;
        applyFilter();
        itemsHeight = displayedItemsHeight(items);
        computeSizes();
        box->setChildrenOffset(0, vScroll->getValue());
        resizeChildren();
        refresh();
    }

    void TreeView::removeRows(const std::shared_ptr<Item> &item) {
        for (const auto &child : item->children) {
            removeRows(child);
        }
        item->children.clear();
        item->parentItem.reset();
        if (pointedItem == item) pointedItem.reset();
        if (anchorItem == item) anchorItem.reset();
        if (clickedItem.lock() == item) clickedItem.reset();
        box->remove(item);
    }

    std::shared_ptr<TreeView::Item> &TreeView::addItem(std::shared_ptr<Widget> item) {
        return addItem(std::move(item), items.size());
    }

    std::shared_ptr<TreeView::Item> &TreeView::addItem(
        std::shared_ptr<Widget> item,
        const std::size_t position) {
        const auto before = position >= items.size() ? items.end()
                                                     : std::next(items.begin(), static_cast<std::ptrdiff_t>(position));
        const auto after = before == items.begin() || before == items.end() ? nullptr : lastRow(*std::prev(before));
        auto &newWidget = *items.insert(before, std::make_shared<Item>(item));
        if (before == items.end()) {
            box->add(newWidget, Alignment::TOPLEFT);
        } else {
            box->addAfter(newWidget, after, Alignment::TOPLEFT);
        }
        addHighlights(newWidget);
        newWidget->handle = std::make_shared<Arrow>();
        newWidget->add(newWidget->handle, Alignment::LEFT, indentResource);
        newWidget->handle->setSize(newWidget->handle->getWidth(), item->getHeight());
        newWidget->handle->setVisible(false);
        newWidget->add(item, Alignment::LEFT);
        newWidget->setSize(1000.0f, item->getHeight());
        newWidget->setDrawBackground(false);
        if (updatingItems) return newWidget;
        if (filter != nullptr) {
            applyFilter();
            itemsHeight = displayedItemsHeight(items);
        } else {
            itemsHeight += newWidget->getRequestedHeight() + box->getPadding() * 2 + 1;
        }
        computeSizes();
        return newWidget;
    }

    std::shared_ptr<TreeView::Item> &TreeView::addItem(
        const std::shared_ptr<Item> &parent,
        std::shared_ptr<Widget> item) {
        return addItem(parent, std::move(item), parent->children.size());
    }

    std::shared_ptr<TreeView::Item> &TreeView::addItem(
        const std::shared_ptr<Item> &parent,
        std::shared_ptr<Widget> item,
        const std::size_t position) {
        auto &siblings = parent->children;
        const auto before = position >= siblings.size()
                                ? siblings.end()
                                : std::next(siblings.begin(), static_cast<std::ptrdiff_t>(position));
        const auto after = before == siblings.begin() ? parent : lastRow(*std::prev(before));
        auto &newWidget = *siblings.insert(before, std::make_shared<Item>(item));
        newWidget->level = parent->level + 1;
        if (after == box->getChildren().back()) {
            box->add(newWidget, Alignment::TOPLEFT);
        } else {
            box->addAfter(newWidget, after, Alignment::TOPLEFT);
        }
        addHighlights(newWidget);
        for (int i = 0; i <= newWidget->level; i++) {
            if (i == (newWidget->level)) {
                newWidget->handle = std::make_shared<Arrow>();
                newWidget->add(newWidget->handle, Alignment::LEFT, indentResource);
                newWidget->handle->setSize(newWidget->handle->getWidth(), item->getHeight());
                newWidget->handle->setVisible(false);
            } else {
                newWidget->add(std::make_shared<Widget>(), Alignment::LEFT, indentResource);
            }
        }
        newWidget->parentItem = parent;
        parent->handle->setOrientation(parent->expanded ? Arrow::DOWN : Arrow::RIGHT);
        parent->handle->setVisible(true);
        newWidget->add(item, Alignment::LEFT);
        newWidget->setSize(1000.0f, item->getHeight());
        newWidget->setDrawBackground(false);
        if (updatingItems) return newWidget;
        if (filter != nullptr) {
            applyFilter();
        }
        const auto displayed = isDisplayed(*newWidget);
        newWidget->setVisible(displayed);
        if (filter != nullptr) {
            itemsHeight = displayedItemsHeight(items);
        } else if (displayed) {
            itemsHeight += newWidget->getRequestedHeight() + box->getPadding() * 2 + 1;
        }
        computeSizes();
        return newWidget;
    }

    void TreeView::expand(
        const std::shared_ptr<Item> &item,
        const bool expanded) {
        if (item->children.empty() || (item->expanded == expanded)) {
            return;
        }
        item->expanded = expanded;
        updateHandle(*item);
        updateExpansionLayout([&] { displayChildren(*item, expanded && isDisplayed(*item)); });
        ctx().events.push(UIEvent::OnExpandItem, {.item = item, .expanded = expanded}, id);
    }

    void TreeView::updateExpansionLayout(const std::function<void()> &updateVisibility) {
        if (updatingItems) return;
        const auto wasFreezed = box->isFreezed();
        box->setFreezed(true);
        try {
            updateVisibility();
        } catch (...) {
            box->setFreezed(wasFreezed);
            throw;
        }
        box->setFreezed(wasFreezed);
        itemsHeight = displayedItemsHeight(items);
        computeSizes();
        resizeChildren();
        box->resizeChildren();
        refresh();
    }

    void TreeView::expand(const std::shared_ptr<Widget> &item) { expand(getItem(item)); }

    void TreeView::expandAll(const bool expanded) { expandAll(nullptr, expanded); }

    void TreeView::expandAll(
        const std::shared_ptr<Item> &item,
        const bool expanded) {
        const auto expandAll = [this, expanded](const std::list<std::shared_ptr<Item>> &list) {
            const auto expandItems = [this,
                                      expanded](const auto &self, const std::list<std::shared_ptr<Item>> &l) -> void {
                for (const auto &i : l) {
                    if (!i->children.empty() && (i->expanded != expanded)) {
                        i->expanded = expanded;
                        updateHandle(*i);
                        ctx().events.push(UIEvent::OnExpandItem, {.item = i, .expanded = expanded}, id);
                    }
                    self(self, i->children);
                }
            };
            expandItems(expandItems, list);
            updateExpansionLayout([&] {
                for (const auto &i : list) {
                    displayChildren(*i, i->expanded && isDisplayed(*i));
                }
            });
        };
        if (item) {
            expandAll({item});
        } else {
            expandAll(items);
        }
    }

    std::shared_ptr<TreeView::Item> TreeView::getItem(const std::shared_ptr<Widget> &item) const {
        const auto find =
            [&item](const auto &self, const std::list<std::shared_ptr<Item>> &list) -> std::shared_ptr<Item> {
            for (const auto &treeItem : list) {
                if (treeItem->item == item) {
                    return treeItem;
                }
                if (const auto &found = self(self, treeItem->children); found != nullptr) {
                    return found;
                }
            }
            return nullptr;
        };
        return find(find, items);
    }

    void TreeView::setSelectionMode(const SelectionMode mode) {
        if (selectionMode == mode) {
            return;
        }
        selectionMode = mode;
        if (mode == SelectionMode::MULTI) {
            return;
        }
        const auto &selected = getSelectedItems();
        const auto &kept = (mode == SelectionMode::SINGLE) && !selected.empty() ? selected.front() : nullptr;
        if (selected.empty() || ((selected.size() == 1) && (kept != nullptr))) {
            return;
        }
        unselect(items);
        setSelected(kept, true);
        anchorItem = kept;
        refresh();
        notifySelection(kept);
    }

    void TreeView::select(
        const std::shared_ptr<Item> &item,
        const bool selected,
        const bool notify,
        const bool display) {
        if ((selectionMode == SelectionMode::NONE) || (item == nullptr) || (item->selected == selected)) {
            return;
        }
        if (selected && (selectionMode == SelectionMode::SINGLE)) {
            unselect(items);
        }
        setSelected(item, selected);
        anchorItem = selected ? item : nullptr;
        if (selected && display) {
            for (auto parent = item->getParentItem(); parent; parent = parent->getParentItem()) {
                expand(parent);
            }
        }
        refresh();
        if (notify) {
            notifySelection(selected ? item : getSelectedItem());
        }
    }

    void TreeView::unselectAll(const bool notify) {
        if (!unselect(items)) {
            return;
        }
        anchorItem = nullptr;
        refresh();
        if (notify) {
            notifySelection(nullptr);
        }
    }

    std::list<std::shared_ptr<TreeView::Item>> TreeView::getSelectedItems() const {
        auto selected = std::list<std::shared_ptr<Item>>{};
        const auto collect = [&selected](const auto &self, const std::list<std::shared_ptr<Item>> &list) -> void {
            for (const auto &item : list) {
                if (item->selected) {
                    selected.push_back(item);
                }
                self(self, item->children);
            }
        };
        collect(collect, items);
        return selected;
    }

    std::shared_ptr<TreeView::Item> TreeView::getSelectedItem() const {
        const auto find = [](const auto &self, const std::list<std::shared_ptr<Item>> &list) -> std::shared_ptr<Item> {
            for (const auto &item : list) {
                if (item->selected) {
                    return item;
                }
                if (const auto &found = self(self, item->children); found != nullptr) {
                    return found;
                }
            }
            return nullptr;
        };
        return find(find, items);
    }

    bool TreeView::setSelected(
        const std::shared_ptr<Item> &item,
        const bool selected) const {
        if ((item == nullptr) || (item->selected == selected)) {
            return false;
        }
        item->selected = selected;
        if (item->selectedHighlight != nullptr) {
            item->selectedHighlight->setVisible(selected);
        }
        if (selected) {
            scrollToItem(item);
        }
        return true;
    }

    void TreeView::scrollToItem(const std::shared_ptr<Item> &item) const {
        if ((box == nullptr) || (vScroll == nullptr) || (item == nullptr)) {
            return;
        }
        if (vScroll->getMax() <= vScroll->getMin()) {
            return;
        }
        auto top = 0.0f;
        auto height = 0.0f;
        for (const auto &row : displayedItems()) {
            const auto rowHeight = row->getRequestedHeight() + box->getPadding() * 2 + 1;
            if (row == item) {
                height = rowHeight;
                break;
            }
            top += rowHeight;
        }
        if (height == 0.0f) {
            return;
        }
        const auto offset = vScroll->getValue();
        if (top < offset) {
            vScroll->setValue(top);
        } else if ((top + height) > (offset + innerHeight)) {
            vScroll->setValue(top + height - innerHeight);
        }
    }

    bool TreeView::unselect(const std::list<std::shared_ptr<Item>> &items) const {
        auto changed = false;
        for (const auto &item : items) {
            changed |= setSelected(item, false);
            changed |= unselect(item->children);
        }
        return changed;
    }

    void TreeView::addHighlights(const std::shared_ptr<Item> &item) const {
        item->pointedHighlight = item->add(std::make_shared<Selection>(), Alignment::FILL, pointedResource, true);
        item->selectedHighlight = item->add(std::make_shared<Selection>(), Alignment::FILL, selectionResource, true);
        item->pointedHighlight->setVisible(false);
        item->selectedHighlight->setVisible(false);
    }

    void TreeView::highlightPointedItem(const std::shared_ptr<Item> &item) {
        if (item == pointedItem) {
            return;
        }
        if ((pointedItem != nullptr) && (pointedItem->pointedHighlight != nullptr)) {
            pointedItem->pointedHighlight->setVisible(false);
        }
        pointedItem = item;
        if ((pointedItem != nullptr) && (pointedItem->pointedHighlight != nullptr)) {
            pointedItem->pointedHighlight->setVisible(true);
        }
        refresh();
    }

    void TreeView::selectWithModifiers(const std::shared_ptr<Item> &item) {
        if (selectionMode == SelectionMode::NONE) {
            return;
        }
        const auto multi = selectionMode == SelectionMode::MULTI;
        const auto control = multi && (getNativeWindow().getInputModifiers().ctrl);
        const auto shift = multi && (getNativeWindow().getInputModifiers().shift);
        const auto previous = getSelectedItems();
        if (shift && (anchorItem != nullptr)) {
            if (!control) {
                unselect(items);
            }
            selectRange(anchorItem, item);
        } else if (control) {
            setSelected(item, !item->selected);
            anchorItem = item;
        } else {
            unselect(items);
            setSelected(item, true);
            anchorItem = item;
        }
        if (getSelectedItems() == previous) {
            return;
        }
        refresh();
        notifySelection(item->selected ? item : getSelectedItem());
    }

    bool TreeView::selectRange(
        const std::shared_ptr<Item> &from,
        const std::shared_ptr<Item> &to) const {
        const auto &rows = displayedItems();
        auto first = std::ranges::find(rows, from);
        auto last = std::ranges::find(rows, to);
        if ((first == rows.end()) || (last == rows.end())) {
            return false;
        }
        if (first > last) {
            std::swap(first, last);
        }
        auto changed = false;
        for (auto it = first; it <= last; ++it) {
            changed |= setSelected(*it, true);
        }
        return changed;
    }

    void TreeView::notifySelection(const std::shared_ptr<Item> &item) const {
        ctx().events.push(
            UIEvent::OnSelectItem,
            {.index = item == nullptr ? NO_SELECTION : rowIndex(item), .item = item == nullptr ? nullptr : item},
            id);
    }

    void TreeView::notifyDoubleClick(const std::shared_ptr<Item> &item) const {
        ctx().events.push(UIEvent::OnDoubleClickItem, {.index = rowIndex(item), .item = item}, id);
    }

    bool TreeView::isDoubleClick(const std::shared_ptr<Item> &item) {
        const auto now = std::chrono::steady_clock::now();
        const auto doubleClick = (clickedItem.lock() == item) && ((now - clickedTime) <= DOUBLE_CLICK_DELAY);
        clickedItem = doubleClick ? std::weak_ptr<Item>{} : item;
        clickedTime = now;
        return doubleClick;
    }

    std::vector<std::shared_ptr<TreeView::Item>> TreeView::displayedItems() const {
        auto rows = std::vector<std::shared_ptr<Item>>{};
        const auto collect = [&rows](const auto &self, const std::list<std::shared_ptr<Item>> &list) -> void {
            for (const auto &item : list) {
                if (item->filtered) {
                    continue;
                }
                rows.push_back(item);
                if (item->expanded) {
                    self(self, item->children);
                }
            }
        };
        collect(collect, items);
        return rows;
    }

    int32 TreeView::rowIndex(const std::shared_ptr<Item> &item) const {
        const auto &rows = displayedItems();
        const auto it = std::ranges::find(rows, item);
        return it == rows.end() ? NO_SELECTION : static_cast<int32>(std::distance(rows.begin(), it));
    }

    std::shared_ptr<TreeView::Item> TreeView::lastRow(const std::shared_ptr<Item> &item) {
        return item->children.empty() ? item : lastRow(item->children.back());
    }

    bool TreeView::isDisplayed(const Item &item) {
        if (item.filtered) {
            return false;
        }
        for (auto parent = item.getParentItem(); parent != nullptr; parent = parent->getParentItem()) {
            if (!parent->expanded || parent->filtered) {
                return false;
            }
        }
        return true;
    }

    void TreeView::displayChildren(
        const Item &item,
        const bool display) {
        for (const auto &child : item.children) {
            const auto displayed = display && !child->filtered;
            child->setVisible(displayed);
            displayChildren(*child, displayed && child->expanded);
        }
    }

    void TreeView::updateHandle(const Item &item) {
        if (item.handle == nullptr) {
            return;
        }
        item.handle->setOrientation(item.expanded ? Arrow::DOWN : Arrow::RIGHT);
        item.handle->setVisible(std::ranges::any_of(item.children, [](const auto &child) { return !child->filtered; }));
    }

    void TreeView::setFilter(const ItemFilter &newFilter) {
        const auto wasFiltered = filter != nullptr;
        if (!wasFiltered && (newFilter == nullptr)) {
            return;
        }
        if (!wasFiltered) {
            saveExpandedStates(items);
        }
        filter = newFilter;
        if (filter == nullptr) {
            restoreExpandedStates(items);
        }
        if (updatingItems) return;
        applyFilter();
        itemsHeight = displayedItemsHeight(items);
        computeSizes();
        resizeChildren();
        refresh();
    }

    void TreeView::removeFilter() {
        setFilter(nullptr);
        if (updatingItems) return;
        if (const auto &selected = getSelectedItem()) {
            scrollToItem(selected);
        }
    }

    void TreeView::applyFilter() {
        filterItems(items);
        for (const auto &item : items) {
            item->setVisible(!item->filtered);
            displayChildren(*item, !item->filtered && item->expanded);
        }
    }

    bool TreeView::filterItems(const std::list<std::shared_ptr<Item>> &items) {
        auto kept = false;
        for (const auto &item : items) {
            const auto keptChild = filterItems(item->children);
            item->filtered = (filter != nullptr) && !keptChild && !filter(*item);
            if (filter != nullptr && keptChild) {
                item->expanded = true;
            }
            updateHandle(*item);
            kept |= !item->filtered;
        }
        return kept;
    }

    void TreeView::saveExpandedStates(const std::list<std::shared_ptr<Item>> &items) {
        for (const auto &item : items) {
            item->expandedBeforeFilter = item->expanded;
            saveExpandedStates(item->children);
        }
    }

    void TreeView::restoreExpandedStates(const std::list<std::shared_ptr<Item>> &items) {
        for (const auto &item : items) {
            item->expanded = item->expandedBeforeFilter;
            restoreExpandedStates(item->children);
        }
    }

    float TreeView::displayedItemsHeight(const std::list<std::shared_ptr<Item>> &items) const {
        auto height = 0.0f;
        for (const auto &item : items) {
            if (item->filtered) {
                continue;
            }
            height += item->getRequestedHeight() + box->getPadding() * 2 + 1; // cf resizeChildren()
            if (item->expanded) {
                height += displayedItemsHeight(item->children);
            }
        }
        return height;
    }

    std::shared_ptr<TreeView::Item> TreeView::itemAtHandle(
        const std::list<std::shared_ptr<Item>> &items,
        const float x,
        const float y) const {
        for (const auto &item : items) {
            if (item->filtered) {
                continue;
            }
            if (!item->children.empty() && (item->handle != nullptr) && item->handle->getRect().contains(x, y)) {
                return item;
            }
            if (!item->expanded) {
                continue;
            }
            if (const auto &found = itemAtHandle(item->children, x, y); found != nullptr) {
                return found;
            }
        }
        return nullptr;
    }

    std::shared_ptr<TreeView::Item> TreeView::itemAt(
        const std::list<std::shared_ptr<Item>> &items,
        const float x,
        const float y) {
        for (const auto &item : items) {
            if (item->filtered) {
                continue;
            }
            if (item->getRect().contains(x, y)) {
                return item;
            }
            if (!item->expanded) {
                continue;
            }
            if (const auto &found = itemAt(item->children, x, y); found != nullptr) {
                return found;
            }
        }
        return nullptr;
    }

    void TreeView::openContextMenu(
        const std::shared_ptr<Item> &item,
        const float x,
        const float y) {
        if ((contextMenuBuilder == nullptr) || (!isAttached())) {
            return;
        }
        contextMenu = contextMenuBuilder(item, x, y);
        if (contextMenu != nullptr) {
            getWindow().getWidget().addPopup(contextMenu);
        }
    }

    void TreeView::closeContextMenu() {
        if (contextMenu == nullptr) {
            return;
        }
        if (isAttached()) {
            getWindow().getWidget().remove(contextMenu);
        }
        contextMenu = nullptr;
    }

    bool TreeView::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if ((button == MouseButton::wheel) && scrollWithWheel(x, y, 1.0f)) {
            return true;
        }
        if (button != MouseButton::wheel) {
            closeContextMenu();
        }
        if (isEnabled() && isVisible() && box->getRect().contains(x, y)) {
            if (button == MouseButton::left) {
                if (const auto &item = itemAtHandle(items, x, y); item != nullptr) {
                    expand(item, !item->expanded);
                    return true;
                }
                auto selected{false};
                if (const auto &item = itemAt(items, x, y); item != nullptr) {
                    const auto doubleClick = isDoubleClick(item);
                    selected = true;
                    selectWithModifiers(item);
                    ctx().events.push(
                        UIEvent::OnClickItem,
                        {.index = rowIndex(item),
                         .item = item,
                         .modifiers = getNativeWindow().getInputModifiers(),
                         .doubleClick = doubleClick},
                        id);
                    if (doubleClick) {
                        notifyDoubleClick(item);
                    }
                }
                if (!selected) {
                    clickedItem.reset();
                    unselectAll();
                }
            } else if (button == MouseButton::right) {
                clickedItem.reset();
                const auto &item = itemAt(items, x, y);
                unselectAll(item == nullptr);
                select(item);
                openContextMenu(item, x, y);
                ctx().events.push(UIEvent::OnMouseDown, {.button = button, .x = x, .y = y}, id);
                return true;
            }
        }
        return Widget::eventMouseDown(button, x, y);
    }

    bool TreeView::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if ((button == MouseButton::wheel) && scrollWithWheel(x, y, -1.0f)) {
            return true;
        }
        return Widget::eventMouseUp(button, x, y);
    }

    bool TreeView::eventMouseMove(
        const uint32 buttonsState,
        const float x,
        const float y) {
        if ((box != nullptr) && isEnabled() && isVisible()) {
            highlightPointedItem(box->getRect().contains(x, y) ? itemAt(items, x, y) : nullptr);
        }
        return Widget::eventMouseMove(buttonsState, x, y);
    }

    void TreeView::eventMouseLeave() { highlightPointedItem(nullptr); }

    bool TreeView::scrollWithWheel(
        const float x,
        const float y,
        const float notches) const {
        if ((box == nullptr) || !isEnabled() || !isVisible() || !getRect().contains(x, y)) {
            return false;
        }
        if (vScroll->getMax() <= vScroll->getMin()) {
            return false;
        }
        const auto count = box->_getChildren().size();
        if (count == 0) {
            return false;
        }
        const auto itemHeight = itemsHeight / static_cast<float>(count);
        const auto amount = std::max(WHEEL_ITEMS * itemHeight, vScroll->getWheelStep());
        vScroll->setValue(vScroll->getValue() + notches * amount);
        return true;
    }

    void TreeView::eventResize() {
        Widget::eventResize();
        computeSizes();
    }

    void TreeView::eventLostFocus() {
        Widget::eventLostFocus();
        closeContextMenu();
    }

    void TreeView::computeSizes() {
        if (box == nullptr) {
            return;
        }
        innerHeight = box->getHeight() - box->getVBorder() * 2 - box->getPadding() * 2;
        vScroll->setMax(innerHeight <= 0.0f ? 0.0f : std::max(0.0f, itemsHeight - innerHeight));
    }

    void TreeView::onVScrollChange(const UIEventValue &event) {
        if (box->getChildrenOffsetY() != event.value) {
            box->setChildrenOffset(0, event.value);
            closeContextMenu();
        }
    }

}
