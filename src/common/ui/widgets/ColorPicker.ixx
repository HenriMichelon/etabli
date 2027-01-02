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

export module etabli.ui.color_selector;

import std;
import etabli.context;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.panel;
import etabli.ui.color_slider;
import etabli.ui.color_wheel;
import etabli.ui.spin_box;
import etabli.ui.tab_bar;
import etabli.ui.text;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * %A widget selecting a color with one slider per component & a preview of the result.
     */
    class ColorPicker : public Widget {
    public:
        /**
         * Components of the color
         */
        enum Component { RED, GREEN, BLUE, ALPHA };

        /**
         * Space the components of the color are edited in
         */
        enum Mode {
            RGB,    //! Red, green & blue as they are stored
            HSV,    //! Hue in degrees, saturation & brightness
            LINEAR, //! Red, green & blue converted to the linear space
        };

        //! Number of components of a color
        static constexpr uint32 COMPONENTS{4};
        //! Number of spaces the components can be edited in
        static constexpr uint32 MODES{3};
        //! Largest value of a hue, in degrees
        static constexpr float MAX_HUE{359.0f};
        //! Number of stops of the ramp of the hue, one per primary & secondary color
        static constexpr uint32 HUE_STOPS{6};
        //! Largest value of a component : the sliders select integral values in [0, MAX_VALUE]
        static constexpr float MAX_VALUE{255.0f};
        //! Default height of the preview of the color
        static constexpr float DEFAULT_PREVIEW_HEIGHT{32.0f};
        //! Default height of the wheel selecting the hue & the saturation
        static constexpr float DEFAULT_WHEEL_HEIGHT{150.0f};
        //! Default width of the slider selecting the brightness, in square units
        static constexpr float DEFAULT_BRIGHTNESS_WIDTH{16.0f};
        //! Default height of the row displaying the slider & the spin box of one component
        static constexpr float DEFAULT_ROW_HEIGHT{28.0f};
        //! Default width of the name of a component, in square units
        static constexpr float DEFAULT_LABEL_WIDTH{16.0f};
        //! Default width of the value of a component, in square units, buttons included
        static constexpr float DEFAULT_VALUE_WIDTH{60.0f};
        //! Default height of the bar of tabs selecting the mode
        static constexpr float DEFAULT_TAB_HEIGHT{24.0f};
        //! Names of the components, displayed at the left of the sliders, by mode
        static inline const std::array<std::array<std::string, COMPONENTS>, MODES> LABELS{{
            {"R", "G", "B", "A"},
            {"H", "S", "V", "A"},
            {"R", "G", "B", "A"},
        }};
        //! Default labels of the tabs, in the order of Mode
        static inline const std::array<std::string, MODES> MODE_LABELS{"RGB", "HSV", "Linear"};

        /**
         * Converts the selected color into the color the preview is drawn with, used when the
         * colors of the UI are not in the same space as the selected color.
         */
        using Transform = std::function<Color(const Color &)>;

        /**
         * Creates a color selector.
         */
        ColorPicker(
            const Color &color = {
                0.0f,
                0.0f,
                0.0f,
                1.0f});

        /**
         * Returns the selected color
         */
        const auto &getColor() const { return color; }

        /**
         * Changes the selected color
         */
        void setColor(const Color &color);

        /**
         * Returns the space the components are edited in
         */
        auto getMode() const { return mode; }

        /**
         * Changes the space the components are edited in
         */
        void setMode(Mode mode);

        /**
         * Changes the labels of the tabs selecting the mode, in the order of Mode
         */
        void setModeLabels(
            const std::array<
                std::string,
                MODES> &labels);

        /**
         * Returns the bar of tabs selecting the mode
         */
        auto getTabBar() const { return tabBar; }

        /**
         * Sets the height of the bar of tabs selecting the mode
         */
        void setTabHeight(float height);

        /**
         * Returns the height of the bar of tabs selecting the mode
         */
        auto getTabHeight() const { return tabHeight; }

        /**
         * Returns the widget displayed at the bottom of the picker, left empty for the
         * application to fill it
         */
        auto getFooter() const { return footer; }

        /**
         * Sets the height of the widget displayed at the bottom of the picker
         */
        void setFooterHeight(float height);

        /**
         * Returns the height of the widget displayed at the bottom of the picker
         */
        auto getFooterHeight() const { return footerHeight; }

        /**
         * Sets the conversion applied to the selected color before drawing the preview.
         */
        void setPreviewTransform(const Transform &transform);

        /**
         * Sets the height of the preview of the color.
         */
        void setPreviewHeight(float height);

        /**
         * Returns the height of the preview of the color.
         */
        auto getPreviewHeight() const { return previewHeight; }

        /**
         * Sets the height of the wheel selecting the hue & the saturation
         */
        void setWheelHeight(float height);

        /**
         * Returns the height of the wheel selecting the hue & the saturation
         */
        auto getWheelHeight() const { return wheelHeight; }

        /**
         * Sets the width of the slider selecting the brightness, in square units
         */
        void setBrightnessWidth(float width);

        /**
         * Returns the width of the slider selecting the brightness, in square units
         */
        auto getBrightnessWidth() const { return brightnessWidth; }

        /**
         * Sets the height of the row displaying the slider of one component.
         */
        void setRowHeight(float height);

        /**
         * Returns the height of the row displaying the slider of one component.
         */
        auto getRowHeight() const { return rowHeight; }

        /**
         * Sets the width of the column displaying the names of the components.
         */
        void setLabelWidth(float width);

        /**
         * Returns the width of the column displaying the names of the components.
         */
        auto getLabelWidth() const { return labelWidth; }

        /**
         * Sets the width of the column displaying the values of the components.
         */
        void setValueWidth(float width);

        /**
         * Returns the width of the column displaying the values of the components.
         */
        auto getValueWidth() const { return valueWidth; }

        /**
         * Returns the height needed to display the preview & all the sliders.
         */
        float getAutoHeight() const;

        /**
         * Returns the widget displaying the selected color.
         */
        auto getPreview() const { return preview; }

        /**
         * Returns the wheel selecting the hue & the saturation
         */
        auto getWheel() const { return wheel; }

        /**
         * Returns the slider selecting the brightness, at the right of the wheel
         */
        auto getBrightnessSlider() const { return brightnessSlider; }

        /**
         * Returns the slider of a component
         */
        auto getSlider(const Component component) const { return rows[component].slider; }

        /**
         * Returns the text widget displaying the name of a component
         */
        auto getLabel(const Component component) const { return rows[component].label; }

        /**
         * Returns the spin box displaying the value of a component
         */
        auto getValue(const Component component) const { return rows[component].value; }

        /**
         * Sets the UI resources of the widgets created by the selector.
         * @param resPreview Resource for the box displaying the selected color.
         */
        void setResources(const std::string &resPreview);

        /**
         * Returns the value of one component of a color, in [0.0, 1.0].
         */
        static float componentOf(
            const Color &color,
            uint32 index);

        /**
         * Converts a component from the sRGB space to the linear one
         */
        static float toLinear(float value);

        /**
         * Converts a component from the linear space to the sRGB one
         */
        static float fromLinear(float value);

    private:
        struct Row {
            std::shared_ptr<Widget> widget;
            std::shared_ptr<Text> label;
            std::shared_ptr<SpinBox> value;
            std::shared_ptr<ColorSlider> slider;
        };

        Color color;
        float previewHeight{DEFAULT_PREVIEW_HEIGHT};
        float wheelHeight{DEFAULT_WHEEL_HEIGHT};
        float tabHeight{DEFAULT_TAB_HEIGHT};
        float footerHeight{0.0f};
        Mode mode{RGB};
        float brightnessWidth{DEFAULT_BRIGHTNESS_WIDTH};
        float rowHeight{DEFAULT_ROW_HEIGHT};
        float labelWidth{DEFAULT_LABEL_WIDTH};
        float valueWidth{DEFAULT_VALUE_WIDTH};
        Transform previewTransform;
        std::string resPreview;
        std::array<std::string, MODES> modeLabels{MODE_LABELS};
        std::shared_ptr<Box> preview;
        std::shared_ptr<TabBar> tabBar;
        std::shared_ptr<Widget> footer;
        std::shared_ptr<Widget> wheelRow;
        std::shared_ptr<ColorWheel> wheel;
        std::shared_ptr<ColorSlider> brightnessSlider;
        std::array<Row, COMPONENTS> rows;

        Color displayed(const Color &color) const;

        std::string previewResource() const;

        std::string wheelResource() const;

        std::string brightnessResource() const;

        std::string tabResource() const;

        std::string footerResource() const;

        float rowsHeight() const;

        float maxOf(uint32 index) const;

        float valueOf(uint32 index) const;

        Color colorWith(
            uint32 index,
            float value) const;

        std::string boxResource(float width) const;

        void applyPreviewColor() const;

        void updateWidgets() const;

        void updateGradients() const;

        void updateWheel() const;

        void onBrightnessChange(float value);

        void updateSizes();

        void onComponentChange(
            uint32 index,
            float value);

        static Color quantize(const Color &color);

        static bool equals(
            const Color &a,
            const Color &b);

        static void setComponentOf(
            Color &color,
            uint32 index,
            float value);
    };

}
