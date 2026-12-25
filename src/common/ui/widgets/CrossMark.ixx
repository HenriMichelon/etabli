export module etabli.ui.cross_mark;

import etabli.context;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * %A x mark
     */
    class CrossMark : public Widget {
    public:
        CrossMark() : Widget{CROSSMARK} { drawBackground = false; }
    };

}
