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

export module etabli.ui.menu;

import std;
import etabli.context;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.event;
import etabli.ui.line;
import etabli.ui.selection;
import etabli.ui.text;
import etabli.ui.core;
import etabli.ui.box;
import etabli.ui.panel;
import etabli.ui.popup;

export namespace etabli::ui {

    /**
     * %A vertical list of text items
     */
    class Menu : public Widget {
    public:
        //! Nno item is highlighted or no item is at a given position
        static constexpr int32 NO_ITEM{-1};

        //! Default padding applied at the left & right of separators & hightlights
        static constexpr int32 HIGHLIGHT_PADDING{1};

        //! Space between the borders of an item & its text
        static constexpr float DEFAULT_ITEM_PADDING{4.0f};

        Menu(Type type = MENU);

        /**
         * Adds an item at the end of the menu.
         * @param label Text of the item.
         * @param shortcut Optional text displayed right aligned, for a keyboard shortcut.
         * @param resource Resource string for the item.
         * @param shorcutResource Resource string for the shortcut.
         * @param leading Optional widget displayed at the left of the text, like a check mark
         *        or a radio button.
         * @return The index (0-based) of the added item, separators excluded.
         */
        int32 addItem(
            const std::string &label,
            const std::string &shortcut = "",
            const std::string &resource = "",
            const std::string &shorcutResource = "",
            const std::shared_ptr<Widget> &leading = nullptr);

        /**
         * Adds an item toggling a submenu on click without emitting OnSelectItem.
         */
        int32 addSubmenu(
            const std::string &label,
            const std::shared_ptr<Menu> &submenu);

        /**
         * Adds a line separating the previous items from the next ones.
         */
        void addSeparator(const std::string &resource = "");

        /**
         * Removes all the items & separators.
         */
        void removeAllItems();

        /**
         * Returns the number of items, separators excluded.
         */
        int32 getCount() const { return static_cast<int32>(items.size()); }

        /**
         * Returns the text widget of an item or nullptr for an invalid index.
         */
        std::shared_ptr<Text> getItem(int32 index) const;

        /**
         * Returns the shortcut text widget of an item or nullptr if the item have no shortcut.
         */
        std::shared_ptr<Text> getItemShortcut(int32 index) const;

        /**
         * Returns the index of the item at a given position or NO_ITEM.
         */
        int32 getItemAt(
            float x,
            float y) const;

        /**
         * Highlights an item, passing NO_ITEM removes the highlight.
         */
        void highlight(int32 index);

        /**
         * Returns the index of the highlighted item or NO_ITEM.
         */
        auto getHighlighted() const { return highlighted; }

        /**
         * Sets the space between the borders of an item & its text
         */
        void setItemPadding(const float padding) { itemPadding = padding; }

        /**
         * Returns the space between the borders of an item & its text.
         */
        auto getItemPadding() const { return itemPadding; }

        /**
         * Returns the height needed to display all the items & separators.
         */
        float getContentHeight() const;

        /**
         * Returns the width needed to display the widest item shortcut included.
         */
        float getContentWidth() const;

        /**
         * Sets the UI resources of the widgets created by the menu.
         * @param resSeparator Resource for the separator lines.
         * @param resHighlight Resource for the highlight of the item under the mouse.
         */
        void setResources(
            const std::string &resSeparator,
            const std::string &resHighlight);

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override;

        void eventResize() override;

        void eventHide() override;

        void eventDetach() override;

    private:
        struct Item {
            std::shared_ptr<Widget> row;
            std::shared_ptr<Text> text;
            std::shared_ptr<Text> shortcut;
            std::shared_ptr<Menu> submenu;
        };

        std::weak_ptr<Menu> parentMenu;
        int32 openedSubmenu{NO_ITEM};
        float itemPadding{DEFAULT_ITEM_PADDING};
        float itemsWidth{0.0f};
        int32 highlighted{NO_ITEM};
        std::string separatorResource;
        std::shared_ptr<Selection> highlightWidget;
        std::vector<Item> items;
        std::vector<std::shared_ptr<Widget>> stacked;

        void closeSubmenus();

        void layoutSubmenus();
    };

    /**
     * %a Menu with a background Panel
     */
    class MenuPanel : public Menu {
    public:
        MenuPanel() : Menu(MENUPANEL) {}
        void setResources(
            const std::string &resPanel = "",
            const std::string &resSeparator = "",
            const std::string &resHighlight = "");

    private:
        std::shared_ptr<Panel> panel;
    };

    /**
     * %a Menu with a background Box
     */
    class MenuBox : public Menu {
    public:
        MenuBox() : Menu(MENUBOX) {}

        void setResources(
            const std::string &resBox = "",
            const std::string &resSeparator = "",
            const std::string &resHighlight = "");

    private:
        std::shared_ptr<Box> box;
    };

    /**
     * %A modal Window displaying a menu at an anchor.
     */
    class PopupMenu : public Window {
    public:
        //! Populates the attached menu before its size and position are calculated.
        using BuildCallback = std::function<void(MenuBox &)>;

        //! Receives the selected item index (0-based, separators excluded).
        using SelectCallback = std::function<void(int32)>;

        /**
         * Creates a popup menu, hanging below anchor.x/anchor.y and flipping above
         * when necessary.
         * @param anchor Anchor rectangle
         * @param buildMenu Adds items and separators callback
         * @param onSelect Called on selection
         * @param resource Optional resource string for the MenuBox
         */
        PopupMenu(
            const Rect &anchor,
            const BuildCallback &buildMenu = nullptr,
            const SelectCallback &onSelect = nullptr,
            const std::string &resource = "");

        const auto &getMenu() const { return menu; }
        void showIn(Window &parent);
        void resizeToContent();

        void onAttach() override;

        bool onMouseDown(
            const MouseButton button,
            float,
            float) override;

        bool onKeyDown(const KeyCode key) override;

    private:
        Rect anchor;
        BuildCallback buildMenu;
        SelectCallback onSelect;
        std::string resource;
        std::shared_ptr<MenuBox> menu;
        std::shared_ptr<Popup> popup;
        NativeWindow *popupParent{};

        std::shared_ptr<MenuBox> createMenu(
            Widget &host,
            Alignment alignment);
        static WindowSize getNativeSize(const MenuBox &menu);

        void select(int32 index);
    };

}
