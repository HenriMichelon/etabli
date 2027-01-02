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

export module etabli.ui.list;

import etabli.context;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * Super class for all list-of-widgets based widgets.
     */
    class List : public Widget {
    public:
        //! Value returned by getSelectedIndex() when nothing is selected.
        static constexpr int32 NO_SELECTION{-1};

        /**
         * Creates a List widget of the given type.
         * @param type The concrete widget type (used by subclasses).
         */
        List(Type type);

        /**
         * Adds a widget at the end of the list.
         * @param item Widget to add.
         * @param alignment Placement alignment.
         * @param resource Resource string.
         * @return The index (0-based) of the inserted item.
         */
        virtual int32 addItem(
            const std::shared_ptr<Widget> &item,
            Alignment alignment = Alignment::LEFT,
            const std::string &resource = "");

        /**
         * Removes the item at the given index.
         */
        virtual void removeItem(int32 index);

        /**
         * Removes all items.
         */
        virtual void removeAllItems();

        /**
         * Returns the widget at the given index.
         */
        std::shared_ptr<Widget> getItem(int32 index) const;

        /**
         * Returns the number of items in the list.
         */
        int32 getCount() const;

        /**
         * Returns the index of the selected item, or NO_SELECTION.
         */
        int32 getSelectedIndex() const { return selected; }

        /**
         * Returns the selected widget, or nullptr.
         */
        std::shared_ptr<Widget> getSelectedItem() const;

        /**
         * Selects an item by index. Pass NO_SELECTION to clear the selection.
         */
        void select(int32 index);

        /**
         * Returns the list of item widgets.
         */
        const std::list<std::shared_ptr<Widget>> &getItems() const { return items; }

    protected:
        int32 prevSelected{NO_SELECTION};
        std::list<std::shared_ptr<Widget>> items;

        virtual void computeSizes() = 0;

        virtual void eventSelectItem(int32 index);

    private:
        int32 selected{NO_SELECTION};
    };
}