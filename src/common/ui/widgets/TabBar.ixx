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

export module etabli.ui.tab_bar;

import etabli.context;
import etabli.window_event;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.selection;
import etabli.ui.text;
import etabli.ui.button;
import etabli.ui.arrow;

export namespace etabli::ui {

    /**
     * Position of the bar relatively to the content displayed by the tabs.
     */
    enum class TabPlacement {
        //! The bar is above the content
        TOP,
        //! The bar is below the content
        BOTTOM,
    };

    /**
     * %A horizontal bar of tabs.
     * The bar only draws & selects the tabs.
     */
    class TabBar : public Widget {
    public:
        //! No tab is selected or pointed, or no tab is at a given position
        static constexpr int32 NO_TAB{-1};

        //! Space between the borders of a tab & its content
        static constexpr float DEFAULT_TAB_PADDING{6.0f};

        /**
         * %A tab of the bar.
         */
        struct Tab {
            std::shared_ptr<Widget> row;      //! Widget holding the content of the tab, gives the tab rectangle
            std::shared_ptr<Widget> label;    //! Label of the tab
            std::shared_ptr<Widget> leading;  //! Optional widget displayed at the left of the label, or nullptr
            std::shared_ptr<Widget> trailing; //! Optional widget displayed at the right of the label, or nullptr
            std::shared_ptr<Selection> leadingHighlight;
            std::shared_ptr<Selection> trailingHighlight;
            float width;       //! Width requested by the content of the tab
            std::any userData; //! optional user data

            bool operator==(const Tab &other) const { return row == other.row; }
        };

        /**
         * Creates an empty tab bar.
         */
        TabBar(TabPlacement placement = TabPlacement::TOP);

        /**
         * Adds a tab at the right of the last tab.
         *
         * The first tab added is selected without emitting UIEvent::OnSelectItem.
         * @param label Text of the tab.
         * @param resource Resource string for the text of the tab.
         * @param leading Optional widget displayed at the left of the text, like an icon.
         * @param trailing Optional widget displayed at the right of the text, like a closing cross.
         * @return The index (0-based) of the added tab.
         */
        int32 addTab(
            const std::string &label,
            const std::string &resource = "",
            const std::shared_ptr<Widget> &leading = nullptr,
            const std::shared_ptr<Widget> &trailing = nullptr);

        /**
         * Adds a tab at the right of the last tab.
         *
         * The first tab added is selected without emitting UIEvent::OnSelectItem.
         * @param label Widget displayed by the tab, like an icon or a text.
         * @param resource Resource string for the label of the tab.
         * @param leading Optional widget displayed at the left of the label, like an icon.
         * @param trailing Optional widget displayed at the right of the label, like a closing cross.
         * @return The index (0-based) of the added tab.
         */
        int32 addTab(
            const std::shared_ptr<Widget> &label,
            const std::string &resource = "",
            const std::shared_ptr<Widget> &leading = nullptr,
            const std::shared_ptr<Widget> &trailing = nullptr);

        /**
         * Removes the tab at a given index.
         *
         * Removing the selected tab selects the next one, or the previous one for the last tab,
         * and emits UIEvent::OnSelectItem.
         */
        void removeTab(int32 index);

        void removeTab(const Tab &tab) { return removeTab(getTabIndex(tab)); }

        /**
         * Removes all the tabs, without emitting UIEvent::OnSelectItem.
         */
        void removeAllTabs();

        /**
         * Returns the number of tabs.
         */
        int32 getCount() const { return static_cast<int32>(tabs.size()); }

        /**
         * Returns the tabs, in display order.
         */
        const auto &getTabs() const { return tabs; }

        /**
         * Returns the text widget of a tab, or nullptr for an invalid index.
         */
        template <typename T = Text> std::shared_ptr<T> getTab(int32 index) const;

        /**
         * Returns the index of the tab at a given position or NO_TAB.
         */
        int32 getTabAt(
            float x,
            float y) const;

        /**
         * Selects a tab, NO_TAB or an invalid index removes the selection.
         * @param index Index of the tab to select.
         * @param notify Emit UIEvent::OnSelectItem. Pass false when the application selects a
         *               tab to reflect a state it already applied (no changes)
         */
        void select(
            int32 index,
            bool notify = true);

        void select(
            const Tab &tab,
            const bool notify = true) {
            return select(getTabIndex(tab), notify);
        }

        /**
         * Returns the index of the selected tab or NO_TAB.
         */
        auto getSelected() const { return selected; }

        /**
         * Returns the index of the tab below the mouse cursor or NO_TAB.
         */
        auto getPointed() const { return pointed; }

        /**
         * Sets the space between the borders of a tab & its content.
         */
        void setTabPadding(const float padding) { tabPadding = padding; }

        /**
         * Returns the space between the borders of a tab & its content.
         */
        auto getTabPadding() const { return tabPadding; }

        /**
         * Returns the width needed to display all the tabs.
         */
        float getContentWidth() const;

        /**
         * Returns the height needed to display the highest tab.
         */
        float getContentHeight() const;

        /**
         * Sets the position of the bar relatively to the content displayed by the tabs.
         */
        void setPlacement(TabPlacement placement);

        /**
         * Returns the position of the bar relatively to the content displayed by the tabs.
         */
        auto getPlacement() const { return placement; }

        /**
         * Sets the UI resources of the widgets created by the bar.
         * @param resPointed Resource for the highlights displayed behind the leading & trailing
         * widgets when the mouse is above them.
         * @param resButton Resource for the navigation buttons.
         * @param resArrow Resource for the navigation arrows.
         */
        void setResources(
            const std::string &resPointed,
            const std::string &resButton = "",
            const std::string &resArrow = "") {
            pointedResource = resPointed;
            navigationButtonResource = resButton;
            navigationArrowResource = resArrow;
        }

        /**
         * Enables dragging tabs to reorder them. Disabled by default.
         * Consumers must handle UIEvent::OnMoveItem to update their index mapping.
         */
        void setReorderable(bool enabled);

        void setUserData(
            int32 index,
            const std::any &data);

        bool isReorderable() const { return reorderable; }

        /**
         * Moves a tab to a final index, preserving the selected tab.
         * Emits OnMoveItem with UIEventMoveItem; does not emit OnSelectItem.
         * Invalid indices and moves to the same index are ignored.
         */
        void moveTab(
            int32 from,
            int32 to);

        int32 getTabIndex(const Tab &) const;

        void eventAttach() override;

        void eventResize() override;

        void scrollTabs(bool previous);

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override;

        void eventMouseLeave() override;

    private:
        static constexpr float LAYOUT_SPACING{1.0f};

        int32 firstVisible{0};
        int32 lastVisible{NO_TAB};
        bool revealSelected{false};
        float viewportWidth{-1.0f};
        std::shared_ptr<Button> previousButton, nextButton;

        TabPlacement placement;
        float tabPadding{DEFAULT_TAB_PADDING};
        float tabsWidth{0.0f};
        float tabsHeight{0.0f};
        int32 selected{NO_TAB};
        int32 pointed{NO_TAB};
        bool reorderable{false};
        int32 pressedTab{NO_TAB};
        float pressX{0.0f};
        bool dragging{false};

        void updateNavigation();

        void cancelDrag();
        int32 getDropIndex(float x) const;
        std::string pointedResource;
        std::string navigationButtonResource, navigationArrowResource;
        std::shared_ptr<Selection> pointedHighlight;
        std::vector<Tab> tabs;

        void selectTab(
            int32 index,
            bool notify);

        void pointTab(int32 index);

        float sideWidgetWidth(const Widget &widget) const;

        std::shared_ptr<Selection> addSideWidget(
            const std::shared_ptr<Widget> &row,
            const std::shared_ptr<Widget> &widget,
            Alignment alignment) const;

        void highlightSideWidget(const std::shared_ptr<Selection> &highlight);

        std::shared_ptr<Selection> sideWidgetHighlightAt(
            const Tab &tab,
            float x,
            float y) const;

        static bool isSideWidgetAt(
            const std::shared_ptr<Widget> &side,
            float x,
            float y);

        static bool consumedBySideWidget(
            const Tab &tab,
            float x,
            float y);
    };

    template <typename T> std::shared_ptr<T> TabBar::getTab(const int32 index) const {
        if ((index < 0) || (index >= getCount())) {
            return nullptr;
        }
        return std::dynamic_pointer_cast<T>(tabs[index].label);
    }

}
