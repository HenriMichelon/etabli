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
