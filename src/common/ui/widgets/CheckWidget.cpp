module etabli.ui.check_widget;

import etabli.window_event;
import etabli.types;
import etabli.ui.event;

namespace etabli::ui {

    CheckWidget::CheckWidget(const Type type) : Widget{type} { consumeMouseEvent = false; }

    void CheckWidget::setState(const State newState) {
        if (state == newState) {
            return;
        }
        state = newState;
        resizeChildren();
        refresh();
        ctx().events.push(UIEvent::OnStateChange, {static_cast<int32>(newState)}, id);
    }

    bool CheckWidget::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (!isEnabled() || !isVisible()) return false;
        if (getRect().contains(x, y)) {
            setState(state == CHECK ? UNCHECK : CHECK);
            Widget::eventMouseDown(button, x, y);
            return true;
        }
        return Widget::eventMouseDown(button, x, y);
    }

}
