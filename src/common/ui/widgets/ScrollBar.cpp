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

module etabli.ui.scroll_bar;

import etabli.utils;
import std;
import etabli.ui.alignment;

namespace etabli::ui {

    ScrollBar::ScrollBar(
        const Type type,
        const float min,
        const float max,
        const float value,
        const float step)
        : ValueSelect{
              SCROLLBAR,
              min,
              max,
              value,
              step},
          type{type},
          buttonsPlacement{type == VERTICAL ? BOTTOM : RIGHT} {
        allowFocus = true;
        consumeMouseEvent = true;
        skipInvisibleChildren(true);
    }

    void ScrollBar::setResources(
        const std::string &area,
        const std::string &cage) {
        if (liftArea == nullptr) {
            mouseMoveOnFocus = true;
            buttons = create<SpinButtons>(
                "",
                buttonsAlignment(),
                type == VERTICAL ? SpinButtons::VERTICAL : SpinButtons::HORIZONTAL);
            updateButtonsSize();
            subscribe(UIEvent::OnStep, buttons->id, [this](const EventMessage<UIEventStep> &evt) {
                this->scrollByStep(evt.payload.steps);
            });
            liftArea = create<Box>(area, Alignment::FILL);
            liftCage = create<Box>(cage, Alignment::NONE);
            subscribe(UIEvent::OnMouseDown, liftArea->id, [this](const EventMessage<UIEventMouseButton> &evt) {
                this->onLiftAreaDown(evt.payload);
            });
            subscribe(UIEvent::OnMouseDown, liftCage->id, [this](const EventMessage<UIEventMouseButton> &evt) {
                this->onLiftCageDown(evt.payload);
            });
            liftCage->_setRedrawOnMouseEvent(true);
            liftCage->_setMoveChildrenOnPush(true);
            liftArea->setConsumeMouseEvent(true);
            liftCage->setConsumeMouseEvent(true);
        }
    }

    float ScrollBar::getWheelStep() const { return step * WHEELSTEP_MUX; }

    float ScrollBar::getLongStep() const { return std::max(step * LONGSTEP_MUX, (max - min) * LONGSTEP_RATIO); }

    void ScrollBar::scrollByWheel(const float notches) { setValue(value + notches * getWheelStep()); }

    void ScrollBar::scrollByStep(const float steps) {
        setValue(value + (type == VERTICAL ? -steps : steps) * step * ARROWSTEP_MUX);
    }

    Alignment ScrollBar::buttonsAlignment() const {
        switch (buttonsPlacement) {
        case TOP:
            return Alignment::TOP;
        case LEFT:
            return Alignment::LEFT;
        case RIGHT:
            return Alignment::RIGHT;
        default:
            return Alignment::BOTTOM;
        }
    }

    void ScrollBar::setButtonsPlacement(const ButtonsPlacement placement) {
        require(
            [&] { return (type == VERTICAL) == ((placement == TOP) || (placement == BOTTOM)); },
            "ScrollBar: TOP & BOTTOM are for a vertical bar, LEFT & RIGHT for an horizontal bar");
        if (buttonsPlacement == placement) {
            return;
        }
        buttonsPlacement = placement;
        if (buttons == nullptr) {
            return;
        }
        buttons->setAlignment(buttonsAlignment());
        refresh();
    }

    void ScrollBar::updateButtonsSize() const {
        if (buttons == nullptr) {
            return;
        }
        if (type == VERTICAL) {
            const auto height = std::min(getWidth() * getAspectRatio() * BUTTONS_MUX, getHeight() / 2.0f);
            if (buttons->getRequestedHeight() != height) {
                buttons->setSize(0.0f, height);
            }
        } else {
            const auto width = std::min(getHeight() / getAspectRatio() * BUTTONS_MUX, getWidth() / 2.0f);
            if (buttons->getRequestedWidth() != width) {
                buttons->setSize(width, 0.0f);
            }
        }
    }

    void ScrollBar::eventResize() {
        updateButtonsSize();
        ValueSelect::eventResize();
    }

    bool ScrollBar::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::wheel) {
            return scrollWithWheel(x, y, 1.0f);
        }
        return ValueSelect::eventMouseDown(button, x, y);
    }

    bool ScrollBar::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::wheel) {
            return scrollWithWheel(x, y, -1.0f);
        }
        onScroll = false;
        return ValueSelect::eventMouseUp(button, x, y);
    }

    bool ScrollBar::scrollWithWheel(
        const float x,
        const float y,
        const float notches) {
        if (!isEnabled() || !isVisible() || (max <= min) || !getRect().contains(x, y)) {
            return false;
        }
        scrollByWheel(notches);
        return true;
    }

    bool ScrollBar::eventMouseMove(
        const uint32 button,
        const float x,
        const float y) {
        if (onScroll) {
            if (getRect().contains(x, y)) {
                float diff;
                float size;
                const float nbvalues = max - min;
                if (type == VERTICAL) {
                    diff = y - liftArea->getRect().y;
                    size = liftArea->getHeight() - liftCage->getHeight();
                } else {
                    diff = x - liftArea->getRect().x;
                    size = liftArea->getWidth() - liftCage->getWidth();
                }
                if (diff > scrollStart) {
                    float newval = ((diff - scrollStart) * nbvalues) / size;
                    if (type == VERTICAL) {
                        newval = max - newval;
                    } else {
                        newval += min;
                    }
                    const float prev = value;
                    value = std::min(std::max(newval, min), max);
                    eventValueChange(prev);
                }
                return true;
            } else {
                onScroll = false;
            }
        }
        return ValueSelect::eventMouseMove(button, x, y);
    }

    void ScrollBar::eventRangeChange() {
        if (liftArea == nullptr) {
            return;
        }
        liftCage->setPushed(onScroll);
        const Rect &rect = liftArea->getRect();
        if (rect.width && rect.height && ((max - min) > 0.0f)) {
            liftRefresh(rect);
            ValueSelect::eventRangeChange();
        } else {
            liftCage->setSize(0.0f, 0.0f);
        }
    }

    void ScrollBar::eventValueChange(const float prev) {
        liftCage->setPushed(onScroll);
        const Rect &rect = liftArea->getRect();
        if (rect.width && rect.height && ((max - min) > 0.0f)) {
            liftRefresh(rect);
            ValueSelect::eventValueChange(prev);
        }
    }

    void ScrollBar::onLiftAreaDown(const UIEventMouseButton &event) {
        if (liftCage->getRect().contains(event.x, event.y)) {
            return;
        }
        const float longStep = getLongStep();
        float diff = 0;
        if (type == VERTICAL) {
            if (event.y < liftCage->getRect().y) diff = longStep;
            else if (event.y > (liftCage->getRect().y + liftCage->getHeight())) diff = -longStep;
            else return;
        } else {
            if (event.x < liftCage->getRect().x) diff = -longStep;
            else if (event.x > (liftCage->getRect().x + liftCage->getWidth())) diff = longStep;
            else return;
        }
        const float prev = value;
        value = std::min(std::max(value + diff, min), max);
        eventRangeChange();
        ValueSelect::eventValueChange(prev);
    }

    void ScrollBar::onLiftCageDown(const UIEventMouseButton &event) {
        onScroll = true;
        if (type == VERTICAL) {
            scrollStart = event.y - liftCage->getRect().y;
        } else {
            scrollStart = event.x - liftCage->getRect().x;
        }
    }

    void ScrollBar::liftRefresh(const Rect &rect) const {
        float size;
        if (type == VERTICAL) {
            size = rect.height;
        } else {
            size = rect.width;
        }
        float liftSize = LIFT_MINWIDTH;
        const float nbvalues = max - min;
        if (size >= nbvalues) {
            liftSize = size - nbvalues;
        }
        if (type == VERTICAL) {
            liftCage->setSize(rect.width, liftSize);
            liftSize = liftCage->getHeight();
        } else {
            liftCage->setSize(liftSize, rect.height);
            liftSize = liftCage->getWidth();
        }
        const auto liftPos = ((value - min) * (size - liftSize)) / nbvalues;
        if (type == VERTICAL) {
            // log(to_std::string(liftPos), to_std::string(liftSize), to_std::string(size));
            liftCage->setPos(rect.x, rect.y + size - liftSize - liftPos);
        } else {
            liftCage->setPos(rect.x + liftPos, rect.y);
        }
        liftArea->refresh();
        liftCage->refresh();
    }

}
