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

module etabli.ui.spin_buttons;

import std;
import etabli.main_loop;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;

namespace etabli::ui {

    SpinButtons::SpinButtons(const Orientation orientation)
        : Widget{SPINBUTTONS},
          orientation{orientation} {}

    void SpinButtons::setResources(
        const std::string &resButton,
        const std::string &resArrow) {
        if (upButton != nullptr) {
            return;
        }
        const auto vertical = orientation == VERTICAL;
        upButton = create<Button>(resButton, vertical ? Alignment::TOP : Alignment::RIGHT);
        upArrow = upButton->create<Arrow>(resArrow, Alignment::FILL, vertical ? Arrow::UP : Arrow::RIGHT);
        downButton = create<Button>(resButton, vertical ? Alignment::BOTTOM : Alignment::LEFT);
        downArrow = downButton->create<Arrow>(resArrow, Alignment::FILL, vertical ? Arrow::DOWN : Arrow::LEFT);
        upButton->setTabStop(false);
        downButton->setTabStop(false);
        updateButtonsSize();
        subscribe(UIEvent::OnClick, upButton->id, [this](const EventMessage<UIEventClick> &) { onClick(1.0f); });
        subscribe(UIEvent::OnClick, downButton->id, [this](const EventMessage<UIEventClick> &) { onClick(-1.0f); });
        subscribe(MainLoop::PROCESS, [this](auto) { onProcess(); });
    }

    void SpinButtons::step(const float steps) const { ctx().events.push(UIEvent::OnStep, {.steps = steps}, id); }

    void SpinButtons::onClick(const float steps) {
        if (repeated) {
            repeated = false;
            return;
        }
        step(steps);
    }

    void SpinButtons::onProcess() {
        if (upButton == nullptr) {
            return;
        }
        const auto steps = upButton->isPushed() ? 1.0f : (downButton->isPushed() ? -1.0f : 0.0f);
        if ((steps == 0.0f) || !isEnabled() || !isVisible()) {
            repeating = false;
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (!repeating) {
            repeating = true;
            repeated = false;
            nextRepeat = now + std::chrono::milliseconds{repeatDelay};
            return;
        }
        if ((repeatInterval == 0) || (now < nextRepeat)) {
            return;
        }
        nextRepeat = now + std::chrono::milliseconds{repeatInterval};
        repeated = true;
        step(steps);
    }

    void SpinButtons::setOrientation(const Orientation orientation) {
        if (this->orientation == orientation) {
            return;
        }
        this->orientation = orientation;
        if (upButton == nullptr) {
            return;
        }
        const auto vertical = orientation == VERTICAL;
        upButton->setAlignment(vertical ? Alignment::TOP : Alignment::RIGHT);
        upArrow->setOrientation(vertical ? Arrow::UP : Arrow::RIGHT);
        downButton->setAlignment(vertical ? Alignment::BOTTOM : Alignment::LEFT);
        downArrow->setOrientation(vertical ? Arrow::DOWN : Arrow::LEFT);
        for (const auto &button : {upButton, downButton}) {
            button->setSize(0.0f, 0.0f);
        }
        updateButtonsSize();
        refresh();
    }

    void SpinButtons::updateButtonsSize() const {
        if (upButton == nullptr) {
            return;
        }
        if (orientation == VERTICAL) {
            const auto height = (getHeight() - (getVBorder() + getPadding()) * 2.0f) / 2.0f;
            if (height <= 0.0f) {
                return;
            }
            for (const auto &button : {upButton, downButton}) {
                if (button->getRequestedHeight() != height) {
                    button->setSize(0.0f, height);
                }
            }
        } else {
            const auto width = (getWidth() - (getHBorder() + getPadding()) * 2.0f) / 2.0f;
            if (width <= 0.0f) {
                return;
            }
            for (const auto &button : {upButton, downButton}) {
                if (button->getRequestedWidth() != width) {
                    button->setSize(width, 0.0f);
                }
            }
        }
    }

    void SpinButtons::eventResize() {
        Widget::eventResize();
        updateButtonsSize();
    }

}
