export module etabli.ui.box;

import etabli.context;
import etabli.ui.panel;

export namespace etabli::ui {

    /**
     * %A Panel with borders
     */
    class Box : public Panel {
    public:
        Box() : Panel{BOX} {}

    protected:
        Box(const Type type) : Panel{type} {}
    };

}