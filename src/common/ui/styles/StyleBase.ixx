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

export module etabli.ui.style_base;

import std;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.arrow;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.check_mark;
import etabli.ui.check_widget;
import etabli.ui.color_picker_button;
import etabli.ui.color_selector;
import etabli.ui.color_slider;
import etabli.ui.color_wheel;
import etabli.ui.core;
import etabli.ui.ruler;
import etabli.ui.cross_mark;
import etabli.ui.dialog_box;
import etabli.ui.drop_down_list;
import etabli.ui.foldable_container;
import etabli.ui.frame;
import etabli.ui.grid;
import etabli.ui.grid_cell;
import etabli.ui.icon;
import etabli.ui.icon_image;
import etabli.ui.icon_svg;
import etabli.ui.knob;
import etabli.ui.line;
import etabli.ui.panel;
import etabli.ui.progress_bar;
import etabli.ui.radio_button;
import etabli.ui.rich_text_area;
import etabli.ui.uiresource;
import etabli.ui.scroll_bar;
import etabli.ui.scroll_box;
import etabli.ui.selection;
import etabli.ui.slider;
import etabli.ui.spin_box;
import etabli.ui.spin_buttons;
import etabli.ui.style_resource;
import etabli.ui.tab_bar;
import etabli.ui.table;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.toggle_button;
import etabli.ui.tree_view;

export namespace etabli::ui {

    /**
     * Base class of the built-in vector styles.
     */
    class StyleBase : public Style {
    public:
        ~StyleBase() override = default;

        /**
         * Draws a widget by dispatching on its Widget::Type.
         * @param widget Widget to draw.
         * @param resources Resources used for drawing.
         * @param renderer The 2D renderer.
         * @param before True when called before drawing children, false after.
         */
        void draw(
            const Widget &widget,
            UIResource &resources,
            Vector2DRenderer &renderer,
            bool before) const override;

        /**
         * Parses a resource description string.
         * @param widget Widget to associate resources with.
         * @param resources String describing the style resources.
         */
        void addResource(
            Widget &widget,
            const std::string &resources) override;

        /**
         * Adjusts a widget size to the style borders.
         * @param widget The widget being resized.
         * @param rect The rectangle to adjust.
         * @param resources The widget's UI resources.
         */
        void resize(
            Widget &widget,
            Rect &rect,
            UIResource &resources) override;

        //! Resource string of a sunken container (list boxes, tree views, text areas)
        virtual std::string containerResource() const;

        //! Resource string of a menu separator
        virtual std::string separatorResource() const;

        //! Resource string of a scroll bar
        virtual std::string scrollBarResource() const;

        //! Resource string of the grip of a scroll bar or of the cursor of a slider
        virtual std::string gripResource() const;

        //! Resource string of the mark of a check box
        virtual std::string checkMarkResource() const;

        //! Resource string of one tree view indentation level
        virtual std::string treeIndentResource() const;

        //! Resource string of a selection rectangle
        virtual std::string selectionResource() const;

        //! Resource string of a pointed item rectangle
        virtual std::string highlightResource() const;

        //! Resource string of a push button
        virtual std::string buttonResource() const;

        //! Resource string of a list box
        virtual std::string listBoxResource() const;

        //! Default resources of editable fields, trees and popup menus.
        virtual std::string textEditResource() const;

        virtual std::string treeViewResource() const;

        virtual std::string menuResource() const;

        //! Resource string of a table sort direction indicator
        virtual std::string sortArrowResource() const;

    protected:
        static constexpr float DEFAULT_BORDER{2.0f};
        static constexpr float DEFAULT_FRAME_BORDER{4.0f};
        static constexpr float DEFAULT_FRAME_TITLE_BORDER{2.0f};
        static constexpr float DEFAULT_FRAME_TITLE_OFFSET{8.0f};

        virtual float borderSize() const { return DEFAULT_BORDER; }

        virtual float frameBorderSize() const { return DEFAULT_FRAME_BORDER; }

        float frameTitleBarHeight(const Frame &widget) const;

        virtual void drawPanel(
            const Panel &,
            StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual void drawBox(
            const Widget &,
            const StyleResource &,
            Vector2DRenderer &,
            bool pushable) const = 0;

        virtual void drawLine(
            const Line &,
            const StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual void drawButton(
            const Button &,
            StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual void drawToggleButton(
            ToggleButton &,
            StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual void drawRadioButton(
            const RadioButton &,
            const StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual void drawCheckBox(
            const CheckBox &,
            StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual void drawFrame(
            Frame &,
            StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual void drawProgressBar(
            const ProgressBar &,
            const StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual void drawTabBar(
            const TabBar &,
            const StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual void drawKnob(
            const Knob &,
            const StyleResource &,
            Vector2DRenderer &) const = 0;

        virtual Color markColor(
            const Widget &,
            const StyleResource &) const;

        virtual Color iconColor(
            const Icon &,
            const StyleResource &) const;

        virtual Color disabledTextColor() const { return extractColor("color_text_disabled", shadowDark); }

        virtual void drawSelection(
            const Selection &,
            const StyleResource &,
            Vector2DRenderer &) const;

        virtual void drawTextEdit(
            const TextEdit &,
            Vector2DRenderer &) const;

        void drawTextEditSelection(
            const TextEdit &,
            Vector2DRenderer &) const;

        Color textForeground(
            const Text &,
            const StyleResource &) const;

        void drawText(
            const Text &,
            const StyleResource &,
            Vector2DRenderer &) const;

        void drawRichTextArea(
            const RichTextArea &,
            Vector2DRenderer &) const;

        void drawIconImage(
            const IconImage &,
            const StyleResource &,
            Vector2DRenderer &) const;

        void drawIconSVG(
            const IconSVG &,
            const StyleResource &,
            Vector2DRenderer &) const;

        void drawTreeView(
            const TreeView &,
            const StyleResource &,
            Vector2DRenderer &) const;

        void drawGridLines(
            const Grid &,
            Vector2DRenderer &) const;

        void drawRuler(
            const Ruler &,
            const StyleResource &,
            Vector2DRenderer &) const;

        void drawColorSlider(
            const ColorSlider &,
            const StyleResource &,
            Vector2DRenderer &) const;

        void drawColorWheel(
            const ColorWheel &,
            const StyleResource &,
            Vector2DRenderer &) const;

        Color controlArrowColor(
            const Widget &,
            const StyleResource &) const;

        void drawArrow(
            const Arrow &,
            const StyleResource &,
            Vector2DRenderer &) const;

        void drawProgressBarText(
            const ProgressBar &,
            Vector2DRenderer &,
            const Color &color) const;

        static Rect progressBarTrack(const ProgressBar &);

        static float progressBarRatio(const ProgressBar &);

        static void drawClippedLine(
            const Point2D &start,
            const Point2D &end,
            const Rect &clip,
            Vector2DRenderer &);

        static Color fade(
            const Color &color,
            const Widget &widget);

    private:
        void drawTreeViewLines(
            const std::list<std::shared_ptr<TreeView::Item>> &items,
            const TreeView::Item *parent,
            const Rect &clip,
            Vector2DRenderer &) const;
    };

}
