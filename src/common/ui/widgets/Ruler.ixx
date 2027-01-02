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

export module etabli.ui.ruler;

import std;
import etabli.context;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.core;
import etabli.ui.value_select;

export namespace etabli::ui {

    /**
     * %A horizontal or vertical graduated numeric selector.
     */
    class Ruler : public ValueSelect {
    public:
        enum Orientation { HORIZONTAL, VERTICAL };

        enum Scale { LINEAR, LOGARITHMIC };

        Ruler(
            Orientation orientation = VERTICAL,
            float min = 0.0f,
            float max = 100.0f,
            float value = 0.0f,
            float step = 1.0f,
            Scale scale = LINEAR);

        void setValue(float value) override;

        void setValue(
            float value,
            bool notify);

        auto getOrientation() const { return orientation; }

        void setOrientation(Orientation orientation);

        auto getScale() const { return scale; }

        void setScale(Scale scale);

        void setBackgroundColor(std::optional<Color> color);

        const std::optional<Color> &getBackgroundColor() const { return backgroundColor; }

        void setScaleColor(std::optional<Color> color);

        const std::optional<Color> &getScaleColor() const { return scaleColor; }

        float getValueRatio() const;

        bool onMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool onMouseUp(
            MouseButton button,
            float x,
            float y) override;

        void onHide() override { dragging = false; }

        void onLostFocus() override { dragging = false; }

    protected:
        bool eventMouseMove(
            uint32 buttons,
            float x,
            float y) override;

        void eventRangeChange() override;

    private:
        Orientation orientation;
        Scale scale;
        std::optional<Color> backgroundColor;
        std::optional<Color> scaleColor;
        bool dragging{false};
        void selectValue(
            float x,
            float y);
    };
}
