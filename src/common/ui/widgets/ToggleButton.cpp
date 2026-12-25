module etabli.ui.toggle_button;

import etabli.ui.event;

namespace etabli::ui {

    ToggleButton::ToggleButton() : CheckWidget(TOGGLEBUTTON) {
        moveChildrenOnPush = true;
        redrawOnMouseEvent = true;
        allowFocus = true;
    }

    bool ToggleButton::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (!isEnabled() || !isVisible()) return false;
        CheckWidget::eventMouseUp(button, x, y);
        if (getRect().contains(x, y)) {
            ctx().events.push(UIEvent::OnClick, {}, id);
            return true;
        }
        return false;
    }

}