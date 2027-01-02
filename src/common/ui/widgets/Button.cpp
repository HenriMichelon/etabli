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
