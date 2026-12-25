export module etabli.ui.radio_button;

import etabli.context;
import etabli.window_event;
import etabli.ui.check_widget;

export namespace etabli::ui {
    /**
     * %A grouped two-states button
     */
    class RadioButton : public CheckWidget {
    public:
        RadioButton();

        /**
         * Changes the state of the widget. When the new state is CHECK all the other radio
         * buttons of the group are unchecked.
         */
        void setState(State newState) override;

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;
    };
}
