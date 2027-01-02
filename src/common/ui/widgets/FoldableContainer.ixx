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

export module etabli.ui.foldable_container;

import etabli.context;
import etabli.window_event;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.arrow;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.text;

export namespace etabli::ui {

    /**
     * %A container with a clickable title bar folding & unfolding its content.
     */
    class FoldableContainer : public Widget {
    public:
        //! Vertical border of the title bar
        static constexpr float DEFAULT_TITLE_BORDER{2.0f};

        /**
         * Creates a container displaying a title bar above its content.
         * @param title Text of the title bar.
         * @param folded Initial state, true to hide the content.
         */
        FoldableContainer(
            const std::string &title = "",
            bool folded = false);

        /**
         * Returns the current title of the container.
         */
        const auto &getTitle() const { return title; }

        /**
         * Changes the title of the container.
         */
        void setTitle(const std::string &title);

        /**
         * Returns true if the content is hidden.
         */
        auto isFolded() const { return folded; }

        /**
         * Hides or displays the content & resizes the container.
         */
        void setFolded(bool folded = true);

        /**
         * Displays the content if it is hidden & hides it if it is displayed.
         */
        void toggle() { setFolded(!folded); }

        /**
         * Adds a widget to the content of the container & updates its height.
         * @param child Widget to add.
         * @param alignment Placement of the widget inside the content.
         * @param resource Resource string.
         * @return The added widget.
         */
        std::shared_ptr<Widget> addContent(
            const std::shared_ptr<Widget> &child,
            Alignment alignment = Alignment::TOP,
            const std::string &resource = "");

        /**
         * Creates & adds a widget to the content of the container.
         * @tparam T The type of the widget to create.
         * @tparam Args The types of the arguments to pass to the widget constructor.
         * @param resource Resource string.
         * @param alignment Placement of the widget inside the content.
         * @param args The arguments to pass to the widget constructor.
         * @return The created widget.
         */
        template <
            typename T,
            typename... Args>
        std::shared_ptr<T> createContent(
            const std::string &resource,
            const Alignment alignment,
            Args &&...args) {
            const auto &child = std::make_shared<T>(std::forward<Args>(args)...);
            addContent(child, alignment, resource);
            return child;
        }

        /**
         * Creates & adds a widget to the content of the container.
         * @tparam T The type of the widget to create.
         * @tparam Args The types of the arguments to pass to the widget constructor.
         * @param alignment Placement of the widget inside the content.
         * @param args The arguments to pass to the widget constructor.
         * @return The created widget.
         */
        template <
            typename T,
            typename... Args>
        std::shared_ptr<T> createContent(
            const Alignment alignment,
            Args &&...args) {
            return createContent<T>("", alignment, std::forward<Args>(args)...);
        }

        /**
         * Removes a widget from the content of the container & updates its height.
         */
        void removeContent(const std::shared_ptr<Widget> &child);

        /**
         * Removes all the widgets of the content of the container & updates its height.
         */
        void removeAllContent();

        /**
         * Sets the height of the title bar or zero to adjust it to the height of the title.
         */
        void setTitleBarHeight(float height);

        /**
         * Returns the requested height of the title bar or zero if adjusted to the title.
         */
        auto getTitleBarHeight() const { return titleBarHeight; }

        /**
         * Sets the height of the content when unfolder or zero to adjust it to the widgets it holds.
         */
        void setContentHeight(float height);

        /**
         * Returns the requested height of the content or zero if adjusted to its widgets.
         */
        auto getContentHeight() const { return contentHeight; }

        /**
         * Returns the height needed to display the title.
         */
        float getAutoTitleBarHeight() const;

        /**
         * Returns the height needed to display all the widgets of the content stacked
         * with Alignment::TOP.
         */
        float getAutoContentHeight() const;

        void updateSize();

        /**
         * Returns the clickable title bar.
         */
        auto getTitleBar() const { return titleBar; }

        /**
         * Returns the text widget displaying the title.
         */
        auto getTitleWidget() const { return titleText; }

        /**
         * Returns the arrow displaying the folded state.
         */
        auto getArrow() const { return arrow; }

        /**
         * Returns the widget holding the content.
         */
        auto getContent() const { return content; }

        /**
         * Sets the UI resources of the widgets created by the container.
         * @param resTitleBar Resource for the clickable title bar.
         * @param resArrow Resource for the arrow displaying the folded state.
         */
        void setResources(
            const std::string &resTitleBar,
            const std::string &resArrow);

    private:
        std::string title;
        bool folded;
        float titleBarHeight{0.0f};
        float contentHeight{0.0f};
        std::shared_ptr<Button> titleBar;
        std::shared_ptr<Arrow> arrow;
        std::shared_ptr<Text> titleText;
        std::shared_ptr<Widget> content;

        void updateArrow() const;
    };

}
