export module etabli.ui.selection;

import etabli.context;
import etabli.ui.panel;

export namespace etabli::ui {

    /**
     * Selection behavior
     */
    enum class SelectionMode {
        NONE,   //! Items can't be selected
        SINGLE, //! Only one item at a time can be selected
        MULTI,  //! Several items can be selected with SHIFT & CONTROL
    };

    /**
     * Selection highlight rectangle
     */
    class Selection : public Panel {
    public:
        Selection() : Panel{SELECTION} {}
    };

}