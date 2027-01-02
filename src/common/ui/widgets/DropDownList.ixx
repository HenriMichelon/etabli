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

export module etabli.ui.drop_down_list;

import etabli.event_manager;

import std;
import etabli.context;
import etabli.window_event;
import etabli.types;
import etabli.ui.arrow;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.text;

export namespace etabli::ui {

    /**
     * %A button displaying the selected item of a list of labels, opening a popup
     * list to select another one.
     */
    class DropDownList : public Widget {
    public:
        //! No item is selected or no item have a given label
        static constexpr int32 NO_ITEM{-1};
        //! Default width of the column of the arrow, at the right of the label
        static constexpr float DEFAULT_ARROW_WIDTH{16.0f};
        //! Default maximum number of items displayed at once by the opened list
        static constexpr int32 DEFAULT_MAX_DISPLAYED_ITEMS{10};
        //! Default space between the borders of the items & their labels
        static constexpr float DEFAULT_ITEM_PADDING{4.0f};

        /**
         * Creates a drop-down list.
         * @param items Labels of the items, in display order.
         * @param selected Index of the selected item or NO_ITEM.
         */
        DropDownList(
            const std::vector<std::string> &items = {},
            int32 selected = NO_ITEM);

        /**
         * Adds an item at the end of the list.
         * @return The index (0-based) of the added item.
         */
        int32 addItem(const std::string &label);

        /**
         * Replaces all the items & the selection, closing the list if it is opened.
         *
         * The selection is changed silently : no UIEvent::OnSelectItem event is pushed.
         * @param items Labels of the items, in display order.
         * @param selected Label of the selected item, empty to select nothing.
         */
        void setItems(
            const std::vector<std::string> &items,
            const std::string &selected = {});

        /**
         * Removes all the items, closing the list if it is opened.
         */
        void removeAllItems();

        /**
         * Returns the number of items.
         */
        int32 getCount() const { return static_cast<int32>(items.size()); }

        /**
         * Returns the labels of all the items.
         */
        const auto &getItems() const { return items; }

        /**
         * Returns the label of an item or an empty string for an invalid index.
         */
        std::string getItem(int32 index) const;

        /**
         * Returns the index of the first item with a given label or NO_ITEM.
         */
        int32 indexOf(const std::string &label) const;

        /**
         * Returns the index of the selected item or NO_ITEM.
         */
        auto getSelectedIndex() const { return selected; }

        /**
         * Returns the label of the selected ite, or an empty string.
         */
        std::string getSelectedItem() const { return getItem(selected); }

        /**
         * Selects an item NO_ITEM to select nothing.
         */
        void select(int32 index);

        /**
         * Selects the first item with a given label if any.
         */
        void select(const std::string &label) { select(indexOf(label)); }

        /**
         * Returns the text displayed when no item is selected.
         */
        const auto &getPlaceHolder() const { return placeHolder; }

        /**
         * Changes the text displayed when no item is selected.
         */
        void setPlaceHolder(const std::string &label);

        /** Adds an optional right-aligned action widget to each row. */
        using RowAction = std::function<std::shared_ptr<Widget>(Widget &, int32)>;
        void setRowAction(RowAction action) { rowAction = std::move(action); }

        /**
         * Opens the popup list.
         */
        void open();

        /**
         * Closes the popup list.
         */
        void close();

        /**
         * Returns true if the popup list is currently displayed.
         */
        bool isOpen() const { return popup != nullptr; }

        /**
         * Returns the maximum number of items displayed at once by the opened list.
         */
        auto getMaxDisplayedItems() const { return maxDisplayedItems; }

        /**
         * Changes the maximum number of items displayed at once by the opened list.
         */
        void setMaxDisplayedItems(const int32 count) { maxDisplayedItems = count > 0 ? count : 1; }

        /**
         * Returns the width of the column of the arrow.
         */
        auto getArrowWidth() const { return arrowWidth; }

        /**
         * Changes the width of the column of the arrow.
         */
        void setArrowWidth(float width);

        /**
         * Returns the button displaying the selected item.
         */
        auto getButton() const { return button; }

        /**
         * Returns the widget displaying the label of the selected item.
         */
        auto getLabel() const { return text; }

        /**
         * Returns the arrow displayed at the right of the label.
         */
        auto getArrow() const { return arrow; }

        /**
         * Returns the resource string of the popup list.
         */
        const auto &getListResource() const { return listResource; }

        /**
         * Changes the resource string of the popup list, applied the next time it is opened.
         */
        void setListResource(const std::string &resource) { listResource = resource; }

        /**
         * Sets the UI resources of the widgets created by the drop-down list.
         * @param resButton Resource for the button displaying the selected item.
         * @param resArrow Resource for the arrow displayed at the right of the label.
         * @param resList Resource for the popup list.
         */
        void setResources(
            const std::string &resButton,
            const std::string &resArrow,
            const std::string &resList);

        void onDetach() override;

        void onHide() override;

    private:
        std::vector<std::string> items;
        int32 selected{NO_ITEM};
        std::string placeHolder;
        int32 maxDisplayedItems{DEFAULT_MAX_DISPLAYED_ITEMS};
        float arrowWidth{DEFAULT_ARROW_WIDTH};
        std::string listResource;
        std::shared_ptr<Button> button;
        std::shared_ptr<Text> text;
        std::shared_ptr<Arrow> arrow;
        std::shared_ptr<Window> popup;
        EventSubscriptions popupEvents;
        RowAction rowAction;
        bool skipNextSelection{false};

        std::string arrowResource() const;

        void updateLabel() const;

        void onListSelect(int32 index);
    };

}
