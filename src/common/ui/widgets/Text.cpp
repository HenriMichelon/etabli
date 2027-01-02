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

module etabli.ui.text;

import etabli.ui.core;

namespace etabli::ui {

    Text::Text(const std::string &text)
        : Widget{TEXT},
          text{text} {
        allowChildren = false;
        drawBackground = false;
    }

    void Text::setText(
        const std::string &text,
        bool resizeToFit) {
        this->text = text;
        if (isAttached()) {
            if (!resizeToFit) {
                refresh();
                return;
            }
            float w, h;
            getSize(w, h);
            setSize(w, h);
            if (parent) {
                parent->refresh();
            } else {
                refresh();
            }
        }
    }

    void Text::setFontScale(const float scale) {
        Widget::setFontScale(scale);
        if (isAttached()) {
            float w, h;
            getSize(w, h);
            setSize(w, h);
            if (parent) {
                parent->refresh();
            } else {
                refresh();
            }
        }
    }

    void Text::setColorRole(const std::string &role) {
        colorRole = role;
        if (isAttached()) {
            refresh();
        }
    }

    void Text::setTextColor(const Color &c) {
        colorRole.clear();
        customTextColor = !(c == Color{0, 0, 0, 0});
        textColor = c;
        if (isAttached()) {
            refresh();
        }
    }

    void Text::getSize(
        float &width,
        float &height) const {
        const auto &font = getFont();
        const auto scale = getFontScale();
        font->getSize(text, scale, width, height, getEffectiveLayoutDirection());
        if (isAttached()) {
            width /= getAspectRatio();
        }
    }

    void Text::setSize(
        const float width,
        const float height) {
        if (!isAttached()) {
            return;
        }
        if (width == 0 && height == 0 && rect.width == 0 && rect.height == 0) {
            float w, h;
            getSize(w, h);
            Widget::setSize(w, h);
        } else {
            Widget::setSize(width, height);
        }
    }

    void Text::eventAspectRatioChanged() {
        float width, height;
        getSize(width, height);
        Widget::setSize(width, height);
        Widget::eventAspectRatioChanged();
    }

    void Text::eventAttach() {
        if ((textColor == Color{0, 0, 0, 0})) {
            textColor = getStyle().getTextColor();
        }
        getSize(rect.width, rect.height);
        requestedWidth = rect.width;
        requestedHeight = rect.height;
        Widget::eventAttach();
    }

}
