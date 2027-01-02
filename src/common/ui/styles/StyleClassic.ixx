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

export module etabli.ui.style_classic;

import std;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.core;
import etabli.ui.frame;
import etabli.ui.knob;
import etabli.ui.line;
import etabli.ui.panel;
import etabli.ui.progress_bar;
import etabli.ui.radio_button;
import etabli.ui.style_base;
import etabli.ui.style_resource;
import etabli.ui.tab_bar;
import etabli.ui.toggle_button;

export namespace etabli::ui {

    /**
     * "Classic" vector style UI with 3D look. "Classic" because it was first written in 1996 when Windows 95 3D look
     * was all the rage.
     */
    class StyleClassic : public StyleBase {
    public:
        ~StyleClassic() override = default;

    protected:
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

    private:
        static void drawDiscRelief(
            Vector2DRenderer &,
            const Point2D &center,
            float radius,
            float aspectRatio,
            float width,
            const Color &bright,
            const Color &dark);
    };

}
