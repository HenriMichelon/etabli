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

module etabli.ui.scroll_box;

import std;

namespace etabli::ui {

    ScrollContainer::ScrollContainer() : Widget{SCROLLCONTAINER} {
        setHBorder(1);
        setVBorder(1);
        drawBackground = false;
        allowFocus = false;
    }

    ScrollContainer::ScrollContainer(const Type type) : Widget{type} {
        setHBorder(1);
        setVBorder(1);
        drawBackground = false;
        allowFocus = false;
    }

    std::shared_ptr<Widget> ScrollContainer::addContent(
        const std::shared_ptr<Widget> &child,
        const Alignment alignment,
        const std::string &resource) const {
        const auto w = innerBox->add(child, alignment, resource);
        computeSizes();
        return w;
    }

    void ScrollContainer::removeContent(const std::shared_ptr<Widget> &child) const {
        innerBox->remove(child);
        computeSizes();
    }

    void ScrollContainer::removeAllContent() const {
        innerBox->removeAll();
        computeSizes();
    }

    void ScrollContainer::setResources(
        const std::string &resBox,
        const std::string &resVScroll,
        const std::string &resHScroll) {
        if (innerBox != nullptr) {
            return;
        }
        vscroll = create<VScrollBar>(resVScroll, Alignment::RIGHT);
        hscroll = create<HScrollBar>(resHScroll, Alignment::BOTTOM);
        vscroll->setTabStop(false);
        hscroll->setTabStop(false);
        innerBox = create<Box>(resBox, Alignment::FILL);
        setPadding(0);

        innerBox->setDrawBackground(false);
        innerBox->_setScrollChildren(true);
        vscroll->setStep(4);
        hscroll->setStep(4);

        subscribe(UIEvent::OnResize, innerBox->id, [this](const EventMessage<void> &) { computeSizes(); });

        subscribe(UIEvent::OnShow, id, [this](const EventMessage<void> &) { computeSizes(); });

        subscribe(UIEvent::OnValueChange, vscroll->id, [this](auto evt) { this->onVScrollChange(evt.payload); });
        subscribe(UIEvent::OnValueChange, hscroll->id, [this](auto evt) { this->onHScrollChange(evt.payload); });
    }

    void ScrollContainer::computeSizes() const {
        if ((innerBox == nullptr) || (innerBox->getWidth() <= 0) || (innerBox->getHeight() <= 0)) {
            if (hscroll) {
                hscroll->setMax(0);
            }
            if (vscroll) {
                vscroll->setMax(0);
            }
            return;
        }
        const auto &boxRect = innerBox->getRect();
        const auto insetX = innerBox->getPadding() + innerBox->getHBorder();
        const auto insetY = innerBox->getPadding() + innerBox->getVBorder();
        const auto width = std::max(0.0f, boxRect.width - 2 * insetX);
        const auto height = std::max(0.0f, boxRect.height - 2 * insetY);
        float maxWidth = 0;
        float maxHeight = 0;
        for (const auto &child : innerBox->_getChildren()) {
            if (!child->isVisible()) {
                continue;
            }
            const auto &r = child->getRect();
            maxWidth = std::max(maxWidth, r.x - boxRect.x - insetX + innerBox->getChildrenOffsetX() + r.width);
            maxHeight = std::max(maxHeight, boxRect.y + boxRect.height - insetY + innerBox->getChildrenOffsetY() - r.y);
        }
        hscroll->setMax(std::max(0.0f, maxWidth - width));
        vscroll->setMax(std::max(0.0f, maxHeight - height));
        innerBox->setChildrenOffset(hscroll->getValue(), vscroll->getValue());
    }

    void ScrollContainer::onVScrollChange(const UIEventValue &event) {
        innerBox->setChildrenOffset(hscroll->getValue(), event.value);
        refresh();
    }

    void ScrollContainer::onHScrollChange(const UIEventValue &event) {
        innerBox->setChildrenOffset(event.value, vscroll->getValue());
        refresh();
    }

}