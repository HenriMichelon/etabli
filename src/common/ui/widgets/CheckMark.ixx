export module etabli.ui.check_mark;

import etabli.context;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * %A check mark
     */
    class CheckMark : public Widget {
    public:
        CheckMark() : Widget{CHECKMARK} { drawBackground = false; }
    };

}
