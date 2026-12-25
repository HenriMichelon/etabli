export module etabli.ui.button;

import etabli.context;
import etabli.window_event;
import etabli.types;
import etabli.ui.box;

export namespace etabli::ui {

    /**
     * A clickable Box widget.
     */
    class Button : public Box {
    public:
        Button();

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;
    };

}
