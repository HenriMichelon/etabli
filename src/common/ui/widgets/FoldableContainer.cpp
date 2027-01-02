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

module etabli.ui.foldable_container;

import etabli.utils;
import std;

import etabli.ui.event;

namespace etabli::ui {

    FoldableContainer::FoldableContainer(
        const std::string &title,
        const bool folded)
        : Widget{FOLDABLECONTAINER},
          title{title},
          folded{folded} {
        skipInvisibleChildren(true);
    }

    void FoldableContainer::setResources(
        const std::string &resTitleBar,
        const std::string &resArrow) {
        if (titleBar != nullptr) {
            return;
        }
        titleBar = create<Button>(resTitleBar, Alignment::TOP);
        arrow = titleBar->create<Arrow>(resArrow, Alignment::LEFTCENTER);
        titleText = titleBar->create<Text>(Alignment::LEFTCENTER, title);
        titleText->setColorRole("title");
        content = create<Widget>(Alignment::FILL);
        content->setVisible(!folded);
        updateArrow();
        updateSize();
        subscribe(UIEvent::OnClick, titleBar->id, [this](const EventMessage<UIEventClick> &) { this->toggle(); });
    }

    void FoldableContainer::setTitle(const std::string &title) {
        this->title = title;
        if (titleText != nullptr) {
            titleText->setText(title);
            updateSize();
        }
    }

    void FoldableContainer::setFolded(const bool folded) {
        if (this->folded == folded) {
            return;
        }
        this->folded = folded;
        if (content != nullptr) {
            content->setVisible(!folded);
        }
        updateArrow();
        updateSize();
        refresh();
        ctx().events.push(UIEvent::OnExpandItem, {.item = content, .expanded = !folded}, id);
    }

    std::shared_ptr<Widget> FoldableContainer::addContent(
        const std::shared_ptr<Widget> &child,
        const Alignment alignment,
        const std::string &resource) {
        require(
            [&] { return content != nullptr; },
            "FoldableContainer must be added to a Window before adding content");
        const auto &widget = content->add(child, alignment, resource);
        updateSize();
        return widget;
    }

    void FoldableContainer::removeContent(const std::shared_ptr<Widget> &child) {
        if (content == nullptr) {
            return;
        }
        content->remove(child);
        updateSize();
    }

    void FoldableContainer::removeAllContent() {
        if (content == nullptr) {
            return;
        }
        content->removeAll();
        updateSize();
    }

    void FoldableContainer::setTitleBarHeight(const float height) {
        if (titleBarHeight == height) {
            return;
        }
        titleBarHeight = height;
        updateSize();
    }

    void FoldableContainer::setContentHeight(const float height) {
        if (contentHeight == height) {
            return;
        }
        contentHeight = height;
        updateSize();
    }

    float FoldableContainer::getAutoTitleBarHeight() const {
        if ((titleBar == nullptr) || (titleText == nullptr)) {
            return 0.0f;
        }
        const auto border = titleBar->getVBorder() > 0.0f ? titleBar->getVBorder() : DEFAULT_TITLE_BORDER;
        return titleText->getHeight() + (border + titleBar->getPadding()) * 2;
    }

    float FoldableContainer::getAutoContentHeight() const {
        if (content == nullptr) {
            return 0.0f;
        }
        auto height = (content->getVBorder() + content->getPadding()) * 2;
        for (const auto &child : content->_getChildren()) {
            if (!content->includesChildInLayout(*child)) continue;
            height += child->getRequestedHeight() + content->getPadding() * 2 + 1;
        }
        return height;
    }

    void FoldableContainer::updateSize() {
        if (titleBar == nullptr) {
            return;
        }
        const auto barHeight = titleBarHeight > 0.0f ? titleBarHeight : getAutoTitleBarHeight();
        titleBar->setSize(0.0f, barHeight);
        if ((arrow != nullptr) && (titleText != nullptr)) {
            arrow->setSize(arrow->getRequestedWidth(), titleText->getHeight());
        }
        auto height = (getVBorder() + getPadding()) * 2 + barHeight;
        if (!folded) {
            height += getPadding() * 2 + 1 + (contentHeight > 0.0f ? contentHeight : getAutoContentHeight());
        }
        setSize(requestedWidth, height);
    }

    void FoldableContainer::updateArrow() const {
        if (arrow == nullptr) {
            return;
        }
        arrow->setOrientation(folded ? Arrow::RIGHT : Arrow::DOWN);
    }

}
