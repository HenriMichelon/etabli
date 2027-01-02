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

module etabli.ui.frame;

import etabli.ui.core;

namespace etabli::ui {

    Frame::Frame(const std::string &title)
        : Panel{FRAME},
          title{title} {}

    void Frame::eventAttach() {
        if ((textColor == Color{0, 0, 0, 0})) {
            textColor = getStyle().getTextColor();
        }
        Panel::eventAttach();
    }

    void Frame::setTitle(const std::string &title) {
        this->title = title;
        resizeChildren();
        refresh();
    }

}
