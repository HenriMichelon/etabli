/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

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
