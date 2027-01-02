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

export module etabli.ui.tab_container;

import etabli.context;
import std;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.panel;
import etabli.ui.tab_bar;
import etabli.ui.text;

export namespace etabli::ui {

    /**
     * %A container displaying one widget at a time selected with a TabBar.
     */
    class TabContainer : public Panel {
    public:
        //! No tab is selected or no tab displays a given widget
        static constexpr int32 NO_TAB{TabBar::NO_TAB};

        /**
         * Creates an empty tab container.
         * @param placement Position of the bar of tabs relatively to the displayed widgets.
         */
        TabContainer(TabPlacement placement = TabPlacement::TOP);

        /**
         * Adds a widget displayed by a new tab, added at the right of the last tab.
         *
         * The widget of the first tab added is displayed without emitting UIEvent::OnSelectItem.
         * @param label Text of the tab.
         * @param content Widget displayed when the tab is selected.
         * @param resource Resource string for the text of the tab.
         * @param leading Optional widget displayed at the left of the text, like an icon.
         * @param trailing Optional widget displayed at the right of the text, like a closing cross.
         * @return The added widget.
         */
        std::shared_ptr<Widget> addTab(
            const std::string &label,
            const std::shared_ptr<Widget> &content,
            const std::string &resource = "",
            const std::shared_ptr<Widget> &leading = nullptr,
            const std::shared_ptr<Widget> &trailing = nullptr);

        /**
         * Adds a widget displayed by a new tab, added at the right of the last tab.
         *
         * The widget of the first tab added is displayed without emitting UIEvent::OnSelectItem.
         * @param label Label of the tab.
         * @param content Widget displayed when the tab is selected.
         * @param resource Resource string for the text of the tab.
         * @param leading Optional widget displayed at the left of the text, like an icon.
         * @param trailing Optional widget displayed at the right of the text, like a closing cross.
         * @return The added widget.
         */
        std::shared_ptr<Widget> addTab(
            const std::shared_ptr<Widget> &label,
            const std::shared_ptr<Widget> &content,
            const std::string &resource = "",
            const std::shared_ptr<Widget> &leading = nullptr,
            const std::shared_ptr<Widget> &trailing = nullptr);

        /**
         * Creates a widget displayed by a new tab, added at the right of the last tab.
         * @tparam T The type of the widget to create.
         * @tparam Args The types of the arguments to pass to the widget constructor.
         * @param label Text of the tab.
         * @param args The arguments to pass to the widget constructor.
         * @return The created widget.
         */
        template <
            typename T,
            typename... Args>
        std::shared_ptr<T> createTab(
            const std::string &label,
            Args &&...args) {
            const auto &content = std::make_shared<T>(std::forward<Args>(args)...);
            addTab(label, content);
            return content;
        }

        /**
         * Removes a tab & the widget it displays.
         *
         * Removing the selected tab selects the next one, or the previous one for the last tab.
         */
        void removeTab(int32 index);

        /**
         * Removes all the tabs & the widgets they display.
         */
        void removeAllTabs();

        /**
         * Returns the number of tabs.
         */
        int32 getCount() const { return static_cast<int32>(contents.size()); }

        /**
         * Returns the widget displayed by a tab or nullptr for an invalid index.
         */
        std::shared_ptr<Widget> getContent(int32 index) const;

        /**
         * Returns the widget displayed by the selected tab or nullptr.
         */
        std::shared_ptr<Widget> getSelectedContent() const;

        /**
         * Returns the index of the tab displaying a given widget or NO_TAB.
         */
        int32 getIndexOf(const std::shared_ptr<Widget> &content) const;

        /**
         * Returns the text widget of a tab, or nullptr for an invalid index.
         */
        template <typename T = Text> std::shared_ptr<T> getTab(int32 index) const;

        /**
         * Selects a tab & displays the widget it displays.
         */
        void select(int32 index);

        /**
         * Returns the index of the selected tab or NO_TAB.
         */
        int32 getSelected() const;

        /**
         * Returns the bar displaying the tabs.
         */
        auto getTabBar() const { return tabBar; }

        /**
         * Returns the widget holding the widgets displayed by the tabs.
         */
        auto getContentArea() const { return contentArea; }

        /**
         * Sets the height of the bar of tabs, zero to adjust it to the content of the tabs.
         */
        void setTabBarHeight(float height);

        /**
         * Returns the requested height of the bar of tabs or zero if adjusted to the content.
         */
        auto getTabBarHeight() const { return tabBarHeight; }

        /**
         * Sets the position of the bar of tabs relatively to the displayed widgets.
         */
        void setPlacement(TabPlacement placement);

        /**
         * Returns the position of the bar of tabs relatively to the displayed widgets.
         */
        auto getPlacement() const { return placement; }

        /**
         * Sets the UI resources of the widgets created by the container.
         */
        void setResources(const std::string &resTabBar);

    private:
        TabPlacement placement;
        float tabBarHeight{0.0f};
        std::shared_ptr<TabBar> tabBar;
        std::shared_ptr<Widget> contentArea;
        std::vector<std::shared_ptr<Widget>> contents;

        void displayContent(int32 index);

        bool isContentFocused() const;

        void updateTabBarSize() const;

        void onTabSelect(const UIEventItem &event);
    };

    template <typename T> std::shared_ptr<T> TabContainer::getTab(const int32 index) const {
        return tabBar == nullptr ? nullptr : tabBar->getTab<T>(index);
    }

}
