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