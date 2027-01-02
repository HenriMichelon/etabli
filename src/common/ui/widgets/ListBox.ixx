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

export module etabli.ui.list_box;

import etabli.context;
import etabli.window_event;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.list;
import etabli.ui.scroll_bar;
import etabli.ui.selection;

export namespace etabli::ui {

    /**
     * A scrollable list of widgets
     */
    class ListBox : public List {
    public:
        //! Number of items scrolled by one mouse wheel notch
        static constexpr auto WHEEL_ITEMS{3};

        ListBox();

        int32 addItem(
            const std::shared_ptr<Widget> &item,
            Alignment alignment = Alignment::LEFT,
            const std::string &resource = "") override;

        /**
         * Removes the item at the given index and updates the scroll range.
         */
        void removeItem(int32 index) override;

        /**
         * Sets the UI resources for the list box.
         * @param resBox Resource for the inner background box.
         * @param resScroll Resource for the vertical scroll bar.
         * @param resSel Resource for the selection highlight.
         */
        void setResources(
            const std::string &resBox,
            const std::string &resScroll,
            const std::string &resSel);

        /**
         * Returns the internal selection highlight widget.
         */
        auto getSelectionWidget() const { return selection; }

        /**
         * Returns the internal vertical scroll bar.
         */
        auto getVScrollBar() const { return vscroll; }

        //! SINGLE by default; MULTI supports Ctrl toggling and Shift ranges.
        void setSelectionMode(SelectionMode mode);

        auto getSelectionMode() const { return selectionMode; }

        //! Selected indices in ascending order; getSelectedIndex() is the active row.
        const std::set<int32> &getSelectedIndices() const { return selectedIndices; }

        bool eventKeyDown(KeyCode key) override;

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

    protected:
        void computeSizes() override;

        void eventSelectItem(int32 index) override;

    private:
        SelectionMode selectionMode{SelectionMode::SINGLE};
        std::set<int32> selectedIndices;
        int32 anchor{NO_SELECTION};
        std::vector<std::shared_ptr<Selection>> highlights;
        std::string selectionResource;

        void updateHighlights();

        float topSelected{0};
        float innerHeight{0};
        float totalHeight{0};
        int32 firstDisplayed{0};
        std::shared_ptr<Selection> selection;
        std::shared_ptr<Box> box;
        std::shared_ptr<VScrollBar> vscroll;

        int32 maxDisplay(
            int32 start,
            float height) const;

        bool scrollWithWheel(
            float x,
            float y,
            float notches) const;

        Alignment correctAlignment(Alignment alignment) const;

        void setRectSelected(int32 index);

        float contentTop() const;

        float itemHeight(const std::shared_ptr<Widget> &item) const;

        void onBoxResize();

        void onBoxMouseDown(const UIEventMouseButton &event);

        void onVScrollChange(const UIEventValue &event);
    };

}