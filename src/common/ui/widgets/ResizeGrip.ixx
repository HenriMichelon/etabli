export module etabli.ui.resize_grip;

import etabli.ui.box;
import etabli.ui.core;

export namespace etabli::ui {
    class ResizeGrip final : public Box {
    public:
        ResizeGrip() { redrawOnMouseMove = true; }
    };
}
