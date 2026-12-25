module etabli.ui.button;

import etabli.ui.event;

namespace etabli::ui {

    Button::Button() : Box{BUTTON} {
        moveChildrenOnPush = true;
        redrawOnMouseEvent = true;
        consumeMouseEvent = true;
        allowFocus = true;
    }

    bool Button::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (isPushed()) {
            if (!getRect().contains(x, y)) {
                setPushed(false);
                resizeChildren();
            } else {
                Box::eventMouseUp(button, x, y);
                ctx().events.push(UIEvent::OnClick, UIEventClick{}, id);
                return true;
            }
        }
        Box::eventMouseUp(button, x, y);
        return false;
    }

}
