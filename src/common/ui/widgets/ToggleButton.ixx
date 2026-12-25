export module etabli.ui.toggle_button;

import etabli.context;
import etabli.window_event;
import etabli.ui.check_widget;

export namespace etabli::ui {
    /**
     * A two-states clickable button widget.
     */
    class ToggleButton : public CheckWidget {
    public:
        ToggleButton();

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;
    };
}
