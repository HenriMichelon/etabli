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

export module etabli.ui.scroll_box;

import etabli.context;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.scroll_bar;

export namespace etabli::ui {

    /**
     * A scrollable container with horizontal & vertical scroll bars.
     */
    class ScrollContainer : public Widget {
    public:
        ScrollContainer();

        /**
         * Adds a child widget to the scrollable inner box.
         * @param child Child widget to add.
         * @param alignment Placement alignment inside the inner box.
         * @param resource Resource string.
         * @return The added widget.
         */
        std::shared_ptr<Widget> addContent(
            const std::shared_ptr<Widget> &child,
            Alignment alignment = Alignment::TOPLEFT,
            const std::string &resource = "") const;

        /**
         * Removes a child widget from the inner box.
         */
        void removeContent(const std::shared_ptr<Widget> &child) const;

        /**
         * Removes all children from the inner box.
         */
        void removeAllContent() const;

        /**
         * Sets the UI resources for the scroll box.
         * @param resBox Resource for the inner box.
         * @param resVScroll Resource for the vertical scroll bar.
         * @param resHScroll Resource for the horizontal scroll bar.
         */
        void setResources(
            const std::string &resBox,
            const std::string &resVScroll,
            const std::string &resHScroll);

        /**
         * Returns the inner (scrolled) box.
         */
        auto getInnerBox() const { return innerBox; }

        /**
         * Returns the vertical scroll bar.
         */
        auto getVScrollBar() const { return vscroll; }

        /**
         * Returns the horizontal scroll bar.
         */
        auto getHScrollBar() const { return hscroll; }

    protected:
        ScrollContainer(Type type);

    private:
        std::shared_ptr<Box> innerBox;
        std::shared_ptr<VScrollBar> vscroll;
        std::shared_ptr<HScrollBar> hscroll;

        void computeSizes() const;

        void onVScrollChange(const UIEventValue &event);

        void onHScrollChange(const UIEventValue &event);
    };

}