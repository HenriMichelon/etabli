module etabli.ui.radio_button;

import etabli.ui.core;

namespace etabli::ui {

    RadioButton::RadioButton() : CheckWidget{RADIOBUTTON} { allowFocus = true; }

    void RadioButton::setState(const State newState) {
        if (newState == getState()) {
            return;
        }
        CheckWidget::setState(newState);
        if ((newState != CHECK) || (getParent() == nullptr)) {
            return;
        }
        for (const auto &sibling : getParent()->_getChildren()) {
            if ((sibling.get() != this) && (sibling->getType() == RADIOBUTTON) &&
                (sibling->getGroupIndex() == getGroupIndex())) {
                static_cast<RadioButton *>(sibling.get())->setState(UNCHECK);
            }
        }
    }

    bool RadioButton::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (getRect().contains(x, y)) {
            setState(CHECK);
            Widget::eventMouseDown(button, x, y);
            return true;
        }
        return Widget::eventMouseDown(button, x, y);
    }

}
