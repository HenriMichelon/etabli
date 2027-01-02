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

module etabli.ui.tab_container;

import etabli.utils;
import std;

namespace etabli::ui {

    TabContainer::TabContainer(const TabPlacement placement)
        : Panel{TABCONTAINER},
          placement{placement} {}

    void TabContainer::setResources(const std::string &resTabBar) {
        if (tabBar != nullptr) {
            return;
        }
        tabBar = create<TabBar>(
            resTabBar,
            placement == TabPlacement::TOP ? Alignment::TOP : Alignment::BOTTOM,
            placement);
        contentArea = create<Widget>(Alignment::FILL);
        contentArea->skipInvisibleChildren(true);
        subscribe(UIEvent::OnSelectItem, tabBar->id, [this](auto evt) { this->onTabSelect(evt.payload); });
    }

    std::shared_ptr<Widget> TabContainer::addTab(
        const std::string &label,
        const std::shared_ptr<Widget> &content,
        const std::string &resource,
        const std::shared_ptr<Widget> &leading,
        const std::shared_ptr<Widget> &trailing) {
        return addTab(std::make_shared<Text>(label), content, resource, leading, trailing);
    }

    std::shared_ptr<Widget> TabContainer::addTab(
        const std::shared_ptr<Widget> &label,
        const std::shared_ptr<Widget> &content,
        const std::string &resource,
        const std::shared_ptr<Widget> &leading,
        const std::shared_ptr<Widget> &trailing) {
        require([&] { return tabBar != nullptr; }, "TabContainer must be added to a Window before adding tabs");
        require(
            [&] { return (label != nullptr) && (content != nullptr); },
            "TabContainer tab label & content must not be null");
        contents.push_back(content);
        contentArea->add(content, Alignment::FILL);
        tabBar->addTab(label, resource, leading, trailing);
        updateTabBarSize();
        displayContent(tabBar->getSelected());
        return content;
    }

    void TabContainer::removeTab(const int32 index) {
        if ((index < 0) || (index >= getCount())) {
            return;
        }
        contentArea->remove(contents[index]);
        contents.erase(contents.begin() + index);
        tabBar->removeTab(index);
        updateTabBarSize();
        displayContent(tabBar->getSelected());
    }

    void TabContainer::removeAllTabs() {
        tabBar->removeAllTabs();
        for (const auto &content : contents) {
            contentArea->remove(content);
        }
        contents.clear();
        updateTabBarSize();
        refresh();
    }

    std::shared_ptr<Widget> TabContainer::getContent(const int32 index) const {
        if ((index < 0) || (index >= getCount())) {
            return nullptr;
        }
        return contents[index];
    }

    std::shared_ptr<Widget> TabContainer::getSelectedContent() const { return getContent(getSelected()); }

    int32 TabContainer::getIndexOf(const std::shared_ptr<Widget> &content) const {
        const auto it = std::ranges::find(contents, content);
        return it == contents.end() ? NO_TAB : static_cast<int32>(std::distance(contents.begin(), it));
    }

    void TabContainer::select(const int32 index) {
        if (tabBar == nullptr) {
            return;
        }
        tabBar->select(index);
        displayContent(tabBar->getSelected());
    }

    int32 TabContainer::getSelected() const { return tabBar == nullptr ? NO_TAB : tabBar->getSelected(); }

    void TabContainer::displayContent(const int32 index) {
        const auto refocus = isContentFocused();
        for (int32 i = 0; i < getCount(); i++) {
            contents[i]->setVisible(i == index);
        }
        if (refocus && (index >= 0) && (index < getCount())) {
            contents[index]->setFocus();
        }
        refresh();
    }

    bool TabContainer::isContentFocused() const {
        if (!isAttached() || (contentArea == nullptr)) {
            return false;
        }
        const auto &focused = getWindow().getFocusedWidget();
        if (focused == nullptr) {
            return false;
        }
        for (const auto *widget = focused.get(); widget != nullptr; widget = widget->getParent()) {
            if (widget == contentArea.get()) {
                return true;
            }
        }
        return false;
    }

    void TabContainer::updateTabBarSize() const {
        if (tabBar == nullptr) {
            return;
        }
        tabBar->setSize(0.0f, tabBarHeight > 0.0f ? tabBarHeight : tabBar->getContentHeight());
    }

    void TabContainer::setTabBarHeight(const float height) {
        if (tabBarHeight == height) {
            return;
        }
        tabBarHeight = height;
        updateTabBarSize();
    }

    void TabContainer::setPlacement(const TabPlacement placement) {
        if (this->placement == placement) {
            return;
        }
        this->placement = placement;
        if (tabBar != nullptr) {
            tabBar->setPlacement(placement);
            tabBar->setAlignment(placement == TabPlacement::TOP ? Alignment::TOP : Alignment::BOTTOM);
        }
        refresh();
    }

    void TabContainer::onTabSelect(const UIEventItem &) {
        const auto index = getSelected();
        displayContent(index);
        ctx().events.push(UIEvent::OnSelectItem, {.index = index, .item = getContent(index)}, id);
    }

}
