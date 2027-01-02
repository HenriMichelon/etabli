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

export module etabli.ui.style_material;

import std;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.core;
import etabli.ui.frame;
import etabli.ui.icon;
import etabli.ui.knob;
import etabli.ui.line;
import etabli.ui.panel;
import etabli.ui.progress_bar;
import etabli.ui.radio_button;
import etabli.ui.selection;
import etabli.ui.style_base;
import etabli.ui.style_resource;
import etabli.ui.tab_bar;
import etabli.ui.text_edit;
import etabli.ui.toggle_button;
import etabli.ui.uiresource;

export namespace etabli::ui {

    /**
     * Material Design inspired vector style.
     */
    class StyleMaterial : public StyleBase {
    public:
        //! Default corner radius of the containers
        static constexpr float DEFAULT_CORNER_RADIUS{8.0f};
        //! Default corner radius of the small widgets (check boxes, marks, indicators)
        static constexpr float DEFAULT_SMALL_CORNER_RADIUS{2.0f};
        //! Width of the outlines
        static constexpr float OUTLINE_WIDTH{1.0f};
        //! Width of the outline of the selected/checked widgets
        static constexpr float THICK_OUTLINE_WIDTH{2.0f};
        //! Opacity of the state layer of a pointed widget
        static constexpr float HOVER_OPACITY{0.08f};
        //! Opacity of the state layer of a pushed widget
        static constexpr float PRESSED_OPACITY{0.12f};
        //! Opacity of a disabled widget
        static constexpr float DISABLED_OPACITY{0.38f};
        //! Height of the indicator of the selected tab
        static constexpr float TAB_INDICATOR_HEIGHT{3.0f};

        ~StyleMaterial() override = default;

        bool tracksMouseHover(const Widget &widget) const override;

        void resize(
            Widget &widget,
            Rect &rect,
            UIResource &resources) override;

        std::string containerResource() const override;

        std::string separatorResource() const override;

        std::string scrollBarResource() const override;

        std::string gripResource() const override;

        std::string checkMarkResource() const override;

        std::string listBoxResource() const override;

    protected:
        static constexpr float ROOT_BOX_OUTLINE_INSET{4.0f};

        Color primary{};
        Color onPrimary{};
        Color surface{};
        Color surfaceContainer{};
        Color outline{};
        Color outlineVariant{};

        float cornerRadius{DEFAULT_CORNER_RADIUS};
        float smallCornerRadius{DEFAULT_SMALL_CORNER_RADIUS};

        void updateColorOptions() override;

        void updateOptions() override;

        Color markColor(
            const Widget &,
            const StyleResource &) const override;

        Color iconColor(
            const Icon &,
            const StyleResource &) const override;

        Color disabledTextColor() const override;

        void drawPanel(
            const Panel &,
            StyleResource &,
            Vector2DRenderer &) const override;

        void drawBox(
            const Widget &,
            const StyleResource &,
            Vector2DRenderer &,
            bool pushable) const override;

        void drawLine(
            const Line &,
            const StyleResource &,
            Vector2DRenderer &) const override;

        void drawButton(
            const Button &,
            StyleResource &,
            Vector2DRenderer &) const override;

        void drawToggleButton(
            ToggleButton &,
            StyleResource &,
            Vector2DRenderer &) const override;

        void drawRadioButton(
            const RadioButton &,
            const StyleResource &,
            Vector2DRenderer &) const override;

        void drawCheckBox(
            const CheckBox &,
            StyleResource &,
            Vector2DRenderer &) const override;

        void drawFrame(
            Frame &,
            StyleResource &,
            Vector2DRenderer &) const override;

        void drawProgressBar(
            const ProgressBar &,
            const StyleResource &,
            Vector2DRenderer &) const override;

        void drawTabBar(
            const TabBar &,
            const StyleResource &,
            Vector2DRenderer &) const override;

        void drawKnob(
            const Knob &,
            const StyleResource &,
            Vector2DRenderer &) const override;

        void drawSelection(
            const Selection &,
            const StyleResource &,
            Vector2DRenderer &) const override;

        void drawTextEdit(
            const TextEdit &,
            Vector2DRenderer &) const override;

    private:
        float radiusOf(
            const Rect &rect,
            float radius) const;

        void drawStateLayer(
            const Widget &,
            const Rect &,
            float radius,
            Vector2DRenderer &) const;

        void drawContainer(
            const Widget &,
            const Rect &,
            const StyleResource &,
            Vector2DRenderer &,
            const Color &fill,
            float radius) const;
    };

}
