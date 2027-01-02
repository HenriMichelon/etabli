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

export module etabli.ui.tree_view;

import etabli.context;
import std;
import etabli.window_event;
import etabli.types;
import etabli.ui.arrow;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.panel;
import etabli.ui.popup;
import etabli.ui.scroll_bar;
import etabli.ui.selection;
import etabli.ui.text;

export namespace etabli::ui {

    /**
     * %A widget that displays a hierarchical list of items.
     */
    class TreeView : public Widget {
    public:
        //! Number of items scrolled by one mouse wheel notch
        static constexpr auto WHEEL_ITEMS{1};
        //! Item index used when nothing is selected
        static constexpr int32 NO_SELECTION{-1};
        //! Maximum delay between the two clicks of a double click on an item
        static constexpr std::chrono::milliseconds DOUBLE_CLICK_DELAY{400};

        /**
         * An item within a TreeView.
         */
        class Item : public Widget {
        public:
            std::shared_ptr<Widget> item;                 //! The widget displayed for this item
            std::shared_ptr<Arrow> handle;                //! The expansion handle, hidden for a leaf item
            std::shared_ptr<Selection> selectedHighlight; //! Highlight displayed when the item is selected
            std::shared_ptr<Selection> pointedHighlight;  //! Highlight displayed when the mouse is above the item
            std::weak_ptr<Item> parentItem;               //! Parent item, expired for a root item
            std::list<std::shared_ptr<Item>> children;    //! Child items
            int level{0};                                 //! Depth level in the tree
            bool selected{false};                         //! Whether the item is selected
            bool expanded{false};                         //! Whether the item is expanded
            bool filtered{false};                         //! Whether the item is hidden by the filter
            bool expandedBeforeFilter{false};             //! Expansion state saved when the filter was set

            std::shared_ptr<Item> getParentItem() const { return parentItem.lock(); }

            Item(const std::shared_ptr<Widget> &item) : item{item} {}

            ~Item() override;
        };

        TreeView(std::shared_ptr<VScrollBar> scrollBar = {});

        ~TreeView() override;

        /**
         * Sets the UI resources for the tree view.
         * @param resBox Resource for the background box.
         * @param resScroll Resource for the scroll bar.
         * @param resIndent Resource for the indentation of a level, gives the width of a level.
         * @param resSelection Resource for the highlight of the selected items.
         * @param resPointed Resource for the highlight of the item below the mouse cursor.
         */
        void setResources(
            const std::string &resBox,
            const std::string &resScroll,
            const std::string &resIndent,
            const std::string &resSelection,
            const std::string &resPointed);

        /**
         * Returns the root items of the tree.
         */
        const std::list<std::shared_ptr<Item>> &getItems() const { return items; }

        /**
         * Returns the box displaying the items.
         */
        auto getBox() const { return box; }

        /**
         * Returns the vertical scroll bar.
         */
        auto getVScrollBar() const { return vScroll; }

        /**
         * Removes all items from the tree view.
         */
        void removeAllItems();

        /**
         * Removes an item and its descendants, returns false if the item does not belong to the tree
         */
        bool removeItem(std::shared_ptr<Item> item);

        void updateItems(const std::function<void()> &update);

        /**
         * Adds a root item to the tree view.
         */
        std::shared_ptr<Item> &addItem(std::shared_ptr<Widget> item);

        /**
         * Inserts a root item at a zero-based position.
         */
        std::shared_ptr<Item> &addItem(
            std::shared_ptr<Widget> item,
            std::size_t position);

        /**
         * Adds a child item to a parent item.
         * @param parent The parent item.
         * @param item The widget to add as a child item.
         * @return The created item.
         */
        std::shared_ptr<Item> &addItem(
            const std::shared_ptr<Item> &parent,
            std::shared_ptr<Widget> item);

        /**
         * Inserts a child item at a zero-based position, appending when the position is past the last child.
         */
        std::shared_ptr<Item> &addItem(
            const std::shared_ptr<Item> &parent,
            std::shared_ptr<Widget> item,
            std::size_t position);

        /**
         * Expands or collapses an item, hiding or displaying its children.
         * @param item The item to expand or collapse.
         * @param expanded True to expand.
         */
        void expand(
            const std::shared_ptr<Item> &item,
            bool expanded = true);

        /**
         * Expands the item displaying a given widget.
         */
        void expand(const std::shared_ptr<Widget> &item);

        /**
         * Expands or collapses every item of the tree at once.
         */
        void expandAll(bool expanded = true);

        /**
         * Expands or collapses every item of the tree at once.
         */
        void expandAll(
            const std::shared_ptr<Item> &item,
            bool expanded = true);

        /**
         * Returns the item displaying a given widget or nullptr
         */
        std::shared_ptr<Item> getItem(const std::shared_ptr<Widget> &item) const;

        /**
         * Returns the first item whose user data is equal to a given value or nullptr if not found.
         */
        template <typename T> std::shared_ptr<Item> findByPointerUserData(const std::shared_ptr<T> &userData) const {
            return findByUserData<std::shared_ptr<T>>(userData);
        }

        /**
         * Returns the first item whose user data is equal to a given value or nullptr if not found.
         */
        template <typename T> std::shared_ptr<Item> findByUserData(const T &userData) const {
            const auto find =
                [&userData](const auto &self, const std::list<std::shared_ptr<Item>> &list) -> std::shared_ptr<Item> {
                for (const auto &item : list) {
                    const auto *data = std::any_cast<std::decay_t<T>>(&item->getUserData());
                    if ((data != nullptr) && (*data == userData)) {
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

        /**
         * Returns the displayed item at a given position, nullptr if there is none.
         */
        std::shared_ptr<Item> getItemAt(
            const float x,
            const float y) const {
            return itemAt(items, x, y);
        }

        /**
         * Builds the contextual menu called on a right click in the tree.
         * @param item Item below the cursor, already selected, or nullptr for empty space.
         * @param x    RelativeX position of the click
         * @param y    Relative Y position of the click
         */
        using ContextMenuBuilder = std::function<std::shared_ptr<Popup>(
            const std::shared_ptr<Item> &item, float x, float y)>;

        /**
         * Sets the builder of the contextual menu opened by a right click in the tree,
         * including empty space where the builder receives nullptr.
         */
        void setContextMenu(const ContextMenuBuilder &builder) { contextMenuBuilder = builder; }

        /**
         * Closes the contextual menu.
         */
        void closeContextMenu();

        /**
         * Tells if an item must be displayed when a filter is applied.
         * @param item Item to test.
         * @return True to keep the item, false to hide it.
         */
        using ItemFilter = std::function<bool(const Item &item)>;

        /**
         * Hides the items rejected by a filter.
         */
        void setFilter(const ItemFilter &filter);

        /**
         * Displays all the items again, restoring the expansion states.
         */
        void removeFilter();
        /**
         * Returns true if a filter is currently applied.
         */
        bool isFiltered() const { return filter != nullptr; }

        /**
         * Sets the selection behavior, TreeView::SELECT_SINGLE by default.
         * Leaving TreeView::SELECT_MULTI reduces the current selection to one item at most.
         */
        void setSelectionMode(SelectionMode mode);

        /**
         * Returns the current selection behavior.
         */
        auto getSelectionMode() const { return selectionMode; }

        /**
         * Selects or unselects an item, the other items are left untouched
         * except in TreeView::SELECT_SINGLE mode where the previous selection is cleared.
         * @param item     Item to select or unselect.
         * @param selected True to select, false to unselect.
         * @param notify   Emit UIEvent::OnSelectItem if the selection changed.
         * @param display  If selected expand the parent branch
         */
        void select(
            const std::shared_ptr<Item> &item,
            bool selected = true,
            bool notify = true,
            bool display = false);

        /**
         * Selects an item the same way a direct mouse click on it would
         */
        void selectWithModifiers(const std::shared_ptr<Item> &item);

        /**
         * Unselects every item.
         * @param notify Emit UIEvent::OnSelectItem if the selection changed.
         */
        void unselectAll(bool notify = true);

        /**
         * Returns the selected items, in display order, collapsed items included.
         */
        std::list<std::shared_ptr<Item>> getSelectedItems() const;

        /**
         * Returns the first selected item in display order, nullptr if the selection is empty.
         */
        std::shared_ptr<Item> getSelectedItem() const;

        /**
         * Returns the displayed item currently below the mouse cursor, nullptr if none.
         */
        auto getPointedItem() const { return pointedItem; }

        /**
         * Scroll to a specific item
         */
        void scrollToItem(const std::shared_ptr<Item> &item) const;

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override;

        void eventMouseLeave() override;

        void eventResize() override;

        void eventLostFocus() override;

    protected:
        void refreshItems();

    private:
        std::string indentResource{"width=12;height=1"};
        std::string selectionResource;
        std::string pointedResource;
        float innerHeight;
        float itemsHeight;
        std::list<std::shared_ptr<Item>> items;
        std::shared_ptr<Box> box;
        std::shared_ptr<VScrollBar> vScroll;
        SelectionMode selectionMode{SelectionMode::SINGLE};
        ContextMenuBuilder contextMenuBuilder;
        ItemFilter filter;
        bool updatingItems{false};
        std::shared_ptr<Popup> contextMenu;
        std::shared_ptr<Item> pointedItem;
        std::shared_ptr<Item> anchorItem;
        std::weak_ptr<Item> clickedItem;
        std::chrono::steady_clock::time_point clickedTime{};

        void openContextMenu(
            const std::shared_ptr<Item> &item,
            float x,
            float y);

        void computeSizes();

        void updateExpansionLayout(const std::function<void()> &updateVisibility);

        void removeRows(const std::shared_ptr<Item> &item);

        void applyFilter();

        bool filterItems(const std::list<std::shared_ptr<Item>> &items);

        static void saveExpandedStates(const std::list<std::shared_ptr<Item>> &items);

        static void restoreExpandedStates(const std::list<std::shared_ptr<Item>> &items);

        static void updateHandle(const Item &item);

        void displayChildren(
            const Item &item,
            bool display);

        static bool isDisplayed(const Item &item);

        static std::shared_ptr<Item> lastRow(const std::shared_ptr<Item> &item);

        float displayedItemsHeight(const std::list<std::shared_ptr<Item>> &items) const;

        std::shared_ptr<Item> itemAtHandle(
            const std::list<std::shared_ptr<Item>> &items,
            float x,
            float y) const;

        static std::shared_ptr<Item> itemAt(
            const std::list<std::shared_ptr<Item>> &items,
            float x,
            float y);

        std::vector<std::shared_ptr<Item>> displayedItems() const;

        int32 rowIndex(const std::shared_ptr<Item> &item) const;

        bool selectRange(
            const std::shared_ptr<Item> &from,
            const std::shared_ptr<Item> &to) const;

        bool setSelected(
            const std::shared_ptr<Item> &item,
            bool selected) const;

        bool unselect(const std::list<std::shared_ptr<Item>> &items) const;

        void notifySelection(const std::shared_ptr<Item> &item) const;

        void notifyDoubleClick(const std::shared_ptr<Item> &item) const;

        bool isDoubleClick(const std::shared_ptr<Item> &item);

        void addHighlights(const std::shared_ptr<Item> &item) const;

        void highlightPointedItem(const std::shared_ptr<Item> &item);

        void onVScrollChange(const UIEventValue &event);

        bool scrollWithWheel(
            float x,
            float y,
            float notches) const;
    };
}
