export module etabli.ui.check_widget;

import etabli.context;
import etabli.window_event;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * Base class for all two-states widgets.
     */
    class CheckWidget : public Widget {
    public:
        /**
         * State of the widget.
         */
        enum State {
            UNCHECK = 0,
            CHECK = 1,
        };

        /**
         * Returns the current state of the widget.
         */
        auto getState() const { return state; }

        /**
         * Changes the state of the widget.
         */
        virtual void setState(State newState);

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

    protected:
        CheckWidget(Type type);

    private:
        State state{UNCHECK};
    };
}
