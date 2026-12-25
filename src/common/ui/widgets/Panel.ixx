export module etabli.ui.panel;

import etabli.context;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * A rectangular widget with only a background.
     */
    class Panel : public Widget {
    public:
        Panel() : Widget(PANEL) {}

    protected:
        Panel(const Type type) : Widget(type) {}
    };

}