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

module etabli.ui.tab_bar;

import std;

namespace etabli::ui {

    TabBar::TabBar(const TabPlacement placement)
        : Widget{TABBAR},
          placement{placement} {
        consumeMouseEvent = true;
        redrawOnMouseMove = true;
        skipInvisibleChildren(true);
    }

    void TabBar::eventAttach() {
        nextButton = create<Button>(navigationButtonResource, Alignment::RIGHT);
        nextButton->create<Arrow>(navigationArrowResource, Alignment::FILL, Arrow::RIGHT);
        previousButton = create<Button>(navigationButtonResource, Alignment::RIGHT);
        previousButton->create<Arrow>(navigationArrowResource, Alignment::FILL, Arrow::LEFT);
        subscribe(UIEvent::OnClick, previousButton->id, [this](const EventMessage<UIEventClick> &) {
            scrollTabs(true);
        });
        subscribe(UIEvent::OnClick, nextButton->id, [this](const EventMessage<UIEventClick> &) { scrollTabs(false); });
        updateNavigation();
        Widget::eventAttach();
    }

    void TabBar::scrollTabs(const bool previous) {
        if (tabs.empty()) {
            return;
        }
        firstVisible = std::clamp(firstVisible + (previous ? -1 : 1), 0, getCount() - 1);
        highlightSideWidget(nullptr);
        pointTab(NO_TAB);
        updateNavigation();
        refresh();
    }

    void TabBar::eventResize() {
        if (isFreezed()) {
            return;
        }
        updateNavigation();
        Widget::eventResize();
    }

    void TabBar::updateNavigation() {
        if (!isAttached() || isFreezed() || !previousButton || !nextButton) {
            return;
        }
        setFreezed(true);
        const auto bounds = getRect();
        const auto height = std::max(0.0f, bounds.height - 2 * (getVBorder() + getPadding()));
        const auto spacing = 2 * getPadding() + LAYOUT_SPACING;
        auto controlsWidth = 0.0f;
        for (const auto &child : getChildren()) {
            if (child != nextButton && child != previousButton && child->isVisible() &&
                (child->getAlignment() == Alignment::RIGHT || child->getAlignment() == Alignment::RIGHTCENTER)) {
                controlsWidth += child->getRequestedWidth() + spacing;
            }
        }
        const auto width = std::max(0.0f, bounds.width - 2 * (getHBorder() + getPadding()) - controlsWidth);
        const auto overflow = !tabs.empty() && tabsWidth + (getCount() - 1) * spacing > width;
        const auto buttonWidth = std::min(height / getAspectRatio(), std::max(0.0f, width / 3.0f - spacing));
        const auto available = std::max(0.0f, width - (overflow ? 2 * (buttonWidth + spacing) : 0.0f));
        if (available != viewportWidth) {
            revealSelected = true;
        }
        viewportWidth = available;
        firstVisible = overflow ? std::clamp(firstVisible, 0, std::max(0, getCount() - 1)) : 0;
        if (revealSelected && selected != NO_TAB && overflow) {
            if (selected < firstVisible) {
                firstVisible = selected;
            }
            auto needed = 0.0f;
            for (auto i = firstVisible; i <= selected; ++i) {
                needed += tabs[i].width + spacing;
            }
            while (firstVisible < selected && needed - spacing > available) {
                needed -= tabs[firstVisible++].width + spacing;
            }
        }
        revealSelected = false;
        previousButton->setVisible(overflow);
        nextButton->setVisible(overflow);
        previousButton->setSize(buttonWidth, 0);
        nextButton->setSize(buttonWidth, 0);
        auto usedWidth = 0.0f;
        lastVisible = NO_TAB;
        for (int32 i = 0; i < getCount(); ++i) {
            const auto fits = i >= firstVisible && available > 0 &&
                              (i == firstVisible || (i == lastVisible + 1 && usedWidth + tabs[i].width <= available));
            tabs[i].row->setVisible(fits);
            if (!fits) {
                continue;
            }
            const auto tabWidth = std::min(tabs[i].width, available);
            tabs[i].row->setSize(tabWidth, 0);
            usedWidth += tabWidth + spacing;
            lastVisible = i;
        }
        previousButton->setEnabled(firstVisible > 0);
        nextButton->setEnabled(lastVisible != NO_TAB && lastVisible < getCount() - 1);
        setFreezed(false);
        resizeChildren();
        refresh();
    }

    int32 TabBar::addTab(
        const std::string &label,
        const std::string &resource,
        const std::shared_ptr<Widget> &leading,
        const std::shared_ptr<Widget> &trailing) {
        return addTab(std::make_shared<Text>(label), resource, leading, trailing);
    }

    int32 TabBar::addTab(
        const std::shared_ptr<Widget> &label,
        const std::string &resource,
        const std::shared_ptr<Widget> &leading,
        const std::shared_ptr<Widget> &trailing) {
        const auto labelWidth = label->getRequestedWidth();
        const auto labelHeight = label->getRequestedHeight();
        const auto &row = create<Widget>(Alignment::LEFT);
        row->setPadding(tabPadding);
        const auto &leadingHighlight = addSideWidget(row, leading, Alignment::LEFTCENTER);
        row->add(label, Alignment::LEFTCENTER, resource);
        if ((labelWidth > 0.0f) || (labelHeight > 0.0f)) {
            label->setSize(labelWidth, labelHeight);
        }
        const auto &trailingHighlight = addSideWidget(row, trailing, Alignment::RIGHTCENTER);
        auto width = label->getRequestedWidth() + tabPadding * 2;
        auto height = label->getRequestedHeight() + tabPadding * 2;
        for (const auto &side : {leading, trailing}) {
            if (side == nullptr) {
                continue;
            }
            width += sideWidgetWidth(*side);
            height = std::max(height, side->getRequestedHeight() + tabPadding * 2);
        }
        row->setSize(width, 0);
        tabs.push_back({row, label, leading, trailing, leadingHighlight, trailingHighlight, width});
        tabsWidth += width;
        updateNavigation();
        tabsHeight = std::max(tabsHeight, height);
        if (getCount() == 1) {
            selectTab(0, false);
        } else {
            refresh();
        }
        return getCount() - 1;
    }

    void TabBar::removeTab(const int32 index) {
        if ((index < 0) || (index >= getCount())) {
            return;
        }
        cancelDrag();
        const auto wasSelected = index == selected;
        highlightSideWidget(nullptr);
        remove(tabs[index].row);
        tabsWidth -= tabs[index].width;
        tabs.erase(tabs.begin() + index);
        if (index < firstVisible) {
            --firstVisible;
        }
        revealSelected = true;
        if (pointed == index) {
            pointed = NO_TAB;
        } else if (pointed > index) {
            pointed -= 1;
        }
        if (selected > index) {
            selected -= 1;
        }
        if (wasSelected) {
            selected = NO_TAB;
            selectTab(std::min(index, getCount() - 1), true);
        }
        updateNavigation();
        refresh();
    }

    void TabBar::removeAllTabs() {
        cancelDrag();
        highlightSideWidget(nullptr);
        for (const auto &tab : tabs) {
            remove(tab.row);
        }
        tabs.clear();
        firstVisible = 0;
        tabsWidth = 0.0f;
        tabsHeight = 0.0f;
        selected = NO_TAB;
        pointed = NO_TAB;
        updateNavigation();
        refresh();
    }

    int32 TabBar::getTabAt(
        const float x,
        const float y) const {
        if (!getRect().contains(x, y)) {
            return NO_TAB;
        }
        for (int32 index = 0; index < getCount(); index++) {
            if (!tabs[index].row->isVisible()) {
                continue;
            }
            if (tabs[index].row->getRect().contains(x, y)) {
                return index;
            }
        }
        return NO_TAB;
    }

    void TabBar::select(
        const int32 index,
        const bool notify) {
        const auto newIndex = ((index < 0) || (index >= getCount())) ? NO_TAB : index;
        if (newIndex == selected) {
            revealSelected = true;
            updateNavigation();
            refresh();
            return;
        }
        selectTab(newIndex, notify);
    }

    int32 TabBar::getTabIndex(const Tab &tab) const {
        for (int32 i = 0; i < tabs.size(); i++) {
            if (tab == tabs[i]) return i;
        }
        return NO_TAB;
    }

    void TabBar::selectTab(
        const int32 index,
        const bool notify) {
        selected = ((index < 0) || (index >= getCount())) ? NO_TAB : index;
        revealSelected = true;
        updateNavigation();
        refresh();
        if (notify) {
            ctx().events.push(
                UIEvent::OnSelectItem,
                {.index = selected, .item = selected == NO_TAB ? nullptr : tabs[selected].label},
                id);
        }
    }

    float TabBar::sideWidgetWidth(const Widget &widget) const {
        return widget.getRequestedWidth() + tabPadding * 2 + LAYOUT_SPACING;
    }

    std::shared_ptr<Selection> TabBar::addSideWidget(
        const std::shared_ptr<Widget> &row,
        const std::shared_ptr<Widget> &widget,
        const Alignment alignment) const {
        if (widget == nullptr) {
            return nullptr;
        }
        const auto width = widget->getRequestedWidth();
        const auto height = widget->getRequestedHeight();
        const auto &container = row->create<Widget>(alignment);
        const auto &highlight = container->add(std::make_shared<Selection>(), Alignment::FILL, pointedResource, true);
        highlight->setVisible(false);
        container->add(widget, Alignment::FILL);
        if ((width > 0.0f) || (height > 0.0f)) {
            widget->setSize(width, height);
        }
        container->setSize(widget->getRequestedWidth(), widget->getRequestedHeight());
        return highlight;
    }

    void TabBar::highlightSideWidget(const std::shared_ptr<Selection> &highlight) {
        if (highlight == pointedHighlight) {
            return;
        }
        if (pointedHighlight != nullptr) {
            pointedHighlight->setVisible(false);
        }
        pointedHighlight = highlight;
        if (pointedHighlight != nullptr) {
            pointedHighlight->setVisible(true);
        }
        refresh();
    }

    std::shared_ptr<Selection> TabBar::sideWidgetHighlightAt(
        const Tab &tab,
        const float x,
        const float y) const {
        if (isSideWidgetAt(tab.leading, x, y)) {
            return tab.leadingHighlight;
        }
        if (isSideWidgetAt(tab.trailing, x, y)) {
            return tab.trailingHighlight;
        }
        return nullptr;
    }

    bool TabBar::isSideWidgetAt(
        const std::shared_ptr<Widget> &side,
        const float x,
        const float y) {
        return (side != nullptr) && side->isEnabled() && side->isVisible() && side->getRect().contains(x, y);
    }

    bool TabBar::consumedBySideWidget(
        const Tab &tab,
        const float x,
        const float y) {
        return std::ranges::any_of(std::array{tab.leading, tab.trailing}, [x, y](const auto &side) {
            return isSideWidgetAt(side, x, y) && side->getConsumeMouseEvent();
        });
    }

    void TabBar::pointTab(const int32 index) {
        if (pointed == index) {
            return;
        }
        pointed = index;
        refresh();
    }

    float TabBar::getContentWidth() const {
        return tabsWidth + std::max(0, getCount() - 1) * (LAYOUT_SPACING + 2 * getPadding()) +
               (getHBorder() + getPadding()) * 2;
    }

    float TabBar::getContentHeight() const { return tabsHeight + (getVBorder() + getPadding()) * 2; }

    void TabBar::setPlacement(const TabPlacement placement) {
        if (this->placement == placement) {
            return;
        }
        this->placement = placement;
        refresh();
    }

    void TabBar::setReorderable(const bool enabled) {
        reorderable = enabled;
        if (!enabled) {
            cancelDrag();
        }
    }

    void TabBar::cancelDrag() {
        pressedTab = NO_TAB;
        dragging = false;
    }

    void TabBar::moveTab(
        const int32 from,
        const int32 to) {
        if ((from < 0) || (to < 0) || (from >= getCount()) || (to >= getCount()) || (from == to)) {
            return;
        }
        cancelDrag();
        const auto row = tabs[from].row;
        const auto position = std::ranges::find(children, tabs[to].row);
        children.splice(from < to ? std::next(position) : position, children, std::ranges::find(children, row));
        if (from < to) {
            std::rotate(tabs.begin() + from, tabs.begin() + from + 1, tabs.begin() + to + 1);
        } else {
            std::rotate(tabs.begin() + to, tabs.begin() + from, tabs.begin() + from + 1);
        }
        if (selected == from) {
            selected = to;
        } else if ((from < selected) && (selected <= to)) {
            --selected;
        } else if ((to <= selected) && (selected < from)) {
            ++selected;
        }
        highlightSideWidget(nullptr);
        pointed = NO_TAB;
        revealSelected = true;
        updateNavigation();
        refresh();
        ctx().events.push(UIEvent::OnMoveItem, {.previousIndex = from, .index = to, .item = tabs[to].label}, id);
    }

    int32 TabBar::getDropIndex(const float x) const {
        auto target = 0;
        for (int32 index = 0; index < getCount(); ++index) {
            if (index == pressedTab) {
                continue;
            }
            if (index < firstVisible) {
                ++target;
                continue;
            }
            if (index > lastVisible) {
                break;
            }
            const auto &bounds = tabs[index].row->getRect();
            if (x < bounds.x + bounds.width / 2.0f) {
                break;
            }
            ++target;
        }
        return target;
    }

    bool TabBar::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::left) {
            const auto from = pressedTab;
            const auto drop = dragging && isEnabled() && isVisible() && getTabAt(x, y) != NO_TAB;
            const auto to = drop ? getDropIndex(x) : NO_TAB;
            cancelDrag();
            if (drop) {
                setPushed(false);
                moveTab(from, to);
                return true;
            }
        }
        return Widget::eventMouseUp(button, x, y);
    }

    bool TabBar::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::left) {
            cancelDrag();
        }
        const auto consumed = Widget::eventMouseDown(button, x, y);
        if (!isEnabled() || !isVisible()) {
            return consumed;
        }
        if (button == MouseButton::left) {
            if (const auto index = getTabAt(x, y); (index != NO_TAB) && !consumedBySideWidget(tabs[index], x, y)) {
                select(index);
                if (reorderable) {
                    pressedTab = index;
                    pressX = x;
                }
            }
        }
        return consumed;
    }

    bool TabBar::eventMouseMove(
        const uint32 buttonsState,
        const float x,
        const float y) {
        if (!isEnabled() || !isVisible() || !(buttonsState & static_cast<uint32>(MouseButton::left))) {
            cancelDrag();
        }
        if (pressedTab != NO_TAB) {
            dragging = dragging || std::abs(x - pressX) >= 4.0f;
            if (dragging) {
                highlightSideWidget(nullptr);
                pointTab(getTabAt(x, y));
                return true;
            }
        }
        const auto consumed = Widget::eventMouseMove(buttonsState, x, y);
        if (isEnabled() && isVisible()) {
            const auto index = getTabAt(x, y);
            pointTab(index);
            highlightSideWidget(index == NO_TAB ? nullptr : sideWidgetHighlightAt(tabs[index], x, y));
        }
        return consumed;
    }

    void TabBar::eventMouseLeave() {
        cancelDrag();
        highlightSideWidget(nullptr);
        pointTab(NO_TAB);
    }

    void TabBar::setUserData(
        const int32 index,
        const std::any &data) {
        if ((index < 0) || (index >= getCount())) {
            return;
        }
        tabs[index].userData = data;
    }

}
