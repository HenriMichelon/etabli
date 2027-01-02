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

export module etabli.ui.scroll_bar;

import etabli.context;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.event;
import etabli.ui.spin_buttons;
import etabli.ui.value_select;

export namespace etabli::ui {

    /**
     * A scroll bar widget.
     */
    class ScrollBar : public ValueSelect {
    public:
        static constexpr auto LIFT_MINWIDTH{10};     //! Minimum width of the scroll lift
        static constexpr auto LONGSTEP_MUX{5};       //! Multiplier for the smallest long step (page) scroll
        static constexpr auto WHEELSTEP_MUX{2};      //! Multiplier for one mouse wheel notch
        static constexpr auto ARROWSTEP_MUX{3};      //! Multiplier for one arrow click
        static constexpr auto LONGSTEP_RATIO{0.10f}; //! Part of the scrollable range covered by a long step
        static constexpr auto BUTTONS_MUX{2};        //! Length of the two buttons, in width (or height) of the bar

        /**
         * Scroll bar orientation.
         */
        enum Type {
            HORIZONTAL, //! Horizontal scroll bar
            VERTICAL    //! Vertical scroll bar
        };

        /**
         * End of the bar where the two buttons are placed.
         */
        enum ButtonsPlacement {
            BOTTOM, //! Under the track of a vertical bar (default)
            TOP,    //! Above the track of a vertical bar
            RIGHT,  //! At the right of the track of an horizontal bar (default)
            LEFT,   //! At the left of the track of an horizontal bar
        };

        /**
         * Constructor.
         * @param type Orientation (HORIZONTAL or VERTICAL).
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Step increment.
         */
        ScrollBar(

            Type type = HORIZONTAL,
            float min = 0,
            float max = 100,
            float value = 0,
            float step = 1);

        /**
         * Returns the scroll bar orientation.
         */
        Type getScrollBarType() const { return type; }

        /**
         * Returns the two arrow buttons at the end of the bar.
         */
        auto getButtons() const { return buttons; }

        /**
         * Returns the end of the bar where the two buttons are placed
         */
        auto getButtonsPlacement() const { return buttonsPlacement; }

        /**
         * Changes the end of the bar where the two buttons are placed,
         * TOP or BOTTOM for a vertical bar, LEFT or RIGHT for an horizontal bar
         */
        void setButtonsPlacement(ButtonsPlacement placement);

        /**
         * Sets the UI resources for the scroll bar.
         * @param area Resource for the scroll area.
         * @param cage Resource for the scroll lift.
         */
        void setResources(
            const std::string &area,
            const std::string &cage);

        float getWheelStep() const;

        float getLongStep() const;

        void scrollByWheel(float notches);

    protected:
        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseMove(
            uint32 button,
            float x,
            float y) override;

        void eventRangeChange() override;

        void eventValueChange(float prev) override;

        void eventResize() override;

    private:
        Type type;
        ButtonsPlacement buttonsPlacement;
        bool onScroll{false};
        float scrollStart{0};
        std::shared_ptr<SpinButtons> buttons;
        std::shared_ptr<Box> liftArea;
        std::shared_ptr<Box> liftCage;

        Alignment buttonsAlignment() const;

        void updateButtonsSize() const;

        void scrollByStep(float steps);

        void onLiftAreaDown(const UIEventMouseButton &event);

        void onLiftCageDown(const UIEventMouseButton &event);

        void liftRefresh(const Rect &rect) const;

        bool scrollWithWheel(
            float x,
            float y,
            float notches);
    };

    /**
     * @class VScrollBar
     * A vertical scroll bar widget.
     */
    class VScrollBar : public ScrollBar {
    public:
        /**
         * Constructor.
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Step increment.
         */
        VScrollBar(
            const float min = 0,
            const float max = 100,
            const float value = 0,
            const float step = 1)
            : ScrollBar(
                  VERTICAL,
                  min,
                  max,
                  value,
                  step) {}
    };

    /**
     * @class HScrollBar
     * A horizontal scroll bar widget.
     */
    class HScrollBar : public ScrollBar {
    public:
        /**
         * Constructor.
         * @param min Minimum value.
         * @param max Maximum value.
         * @param value Initial value.
         * @param step Step increment.
         */
        HScrollBar(
            const float min = 0,
            const float max = 100,
            const float value = 0,
            const float step = 1)
            : ScrollBar(
                  HORIZONTAL,
                  min,
                  max,
                  value,
                  step) {}
    };

}
