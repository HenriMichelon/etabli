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

module etabli.ui.core;

import std;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.resources.font;
import etabli.locale;
import etabli.utils;
import etabli.ui.event;
import etabli.ui.uiresource;

namespace etabli::ui {

    Widget::Widget(const Type type) : type{type} {}

    Widget::~Widget() {
        eventHandlers.clear();
        for (const auto &child : children) {
            child->parent = nullptr;
        }
        children.clear();
        userData.reset();
    }

    uint32 Widget::redraw(uint32 layer) {
        if (!isVisible()) {
            return layer;
        }
        if ((parent != nullptr) && !parent->getRect().intersects(rect)) {
            if ((drawingSession != INVALID_ID) || (overlayDrawingSession != INVALID_ID)) {
                releaseDrawingSessions();
                refresh();
            }
            return layer;
        }
        if (type == POPUP || type == RADIALPIEMENU) {
            ++layer;
        }

        const bool redrawSessions = dirty || drawingLayer != layer;
        if (redrawSessions) {
            dirty = false;
            drawingLayer = layer;
            auto &renderer = getRenderer();
            drawingSession = renderer.beginDraw(drawingSession, layer);
            const auto &s = getStyle();
            s.draw(*this, *resource, renderer, true);
            if (children.empty()) {
                s.draw(*this, *resource, renderer, false);
            }
            renderer.endDraw();
        } else {
            getRenderer().replaySession(drawingSession);
        }

        uint32 highestLayer = layer;
        for (const auto &child : children) {
            highestLayer = std::max(highestLayer, child->redraw(layer));
        }
        if (!children.empty()) {
            auto &renderer = getRenderer();
            if (redrawSessions) {
                overlayDrawingSession = renderer.beginDraw(overlayDrawingSession, layer);
                getStyle().draw(*this, *resource, renderer, false);
                renderer.endDraw();
            } else {
                renderer.replaySession(overlayDrawingSession);
            }
        }
        return highestLayer;
    }

    bool Widget::isVisible() const {
        auto p = this;
        do {
            if (!p->visible) {
                return false;
            }
        } while ((p = p->parent) != nullptr);
        return (window && window->isVisible());
    }

    bool Widget::includesChildInLayout(const Widget &child) const {
        return child.isAttached() && (!skipInvisibleChildrenEnabled || child.visible);
    }

    void Widget::setVisible(const bool show) {
        if (visible == show) {
            return;
        }
        visible = show;
        if ((parent != nullptr) && parent->skipInvisibleChildrenEnabled) {
            parent->resizeChildren();
        }
        if (visible) {
            eventShow();
        } else {
            eventHide();
            if (parent) {
                parent->refresh();
            }
        }
    }

    void Widget::setEnabled(const bool isEnabled) {
        if (enabled == isEnabled) {
            return;
        }
        enabled = isEnabled;
        if (enabled) {
            eventEnable();
        } else {
            eventDisable();
        }
    }

    void Widget::setPos(
        const float x,
        const float y) {
        if ((x == rect.x) && (y == rect.y)) {
            return;
        }
        eventMove(x, y);
    }

    void Widget::setSize(
        const float width,
        const float height) {
        if (parent) {
            parent->refresh();
        }
        requestedWidth = width;
        requestedHeight = height;
        rect.width = width;
        rect.height = height;
        eventResize();
    }

    void Widget::setLayoutRect(const Rect &rect) {
        const auto width = requestedWidth;
        const auto height = requestedHeight;
        setRect(rect);
        requestedWidth = width;
        requestedHeight = height;
    }

    void Widget::setResource(std::shared_ptr<UIResource> res) {
        resource = std::move(res);
        refresh();
    }

    std::shared_ptr<Widget> Widget::setFocus(const bool focus) {
        if (focus) {
            if (!enabled || !isVisible()) {
                return nullptr;
            }
            if (!allowFocus) {
                for (const auto &child : children) {
                    const auto w = child->setFocus(focus);
                    if (w) {
                        return w;
                    }
                }
                return nullptr;
            }
        }

        if (focused != focus) {
            focused = focus;
            if (focus) {
                if (!freezed) {
                    refresh();
                }
                if (window) {
                    window->setFocusedWidget(shared_from_this());
                }
                eventGotFocus();
            } else {
                if (window && (window->getFocusedWidget().get() == this)) {
                    window->clearFocusedWidget();
                }
                eventLostFocus();
            }
        } else if (focus && window) {
            window->setFocusedWidget(shared_from_this());
        }
        return shared_from_this();
    }

    void Widget::_allowFocus(const bool allow) {
        allowFocus = allow;
        for (const auto &child : children) {
            child->_allowFocus(allow);
        }
    }

    void Widget::_collectTabStops(std::vector<std::shared_ptr<Widget>> &tabStops) {
        if (!enabled || !isVisible()) {
            return;
        }
        if (allowFocus && tabStop) {
            tabStops.push_back(shared_from_this());
        }
        for (const auto &child : children) {
            child->_collectTabStops(tabStops);
        }
    }

    std::shared_ptr<Font> Widget::getFont() const {
        require([&] { return isAttached(); }, "Widget must be added to another widget before use");
        return (font ? font : parent ? parent->getFont() : window->getFont());
    }

    void Widget::insertChild(
        const ChildIterator position,
        const std::shared_ptr<Widget> &child,
        const Alignment alignment,
        const std::string &resource,
        const bool overlap) {
        if (!allowChildren) {
            return;
        }
        if (!child || child->parent || child->window) {
            throw std::runtime_error("A child widget must exist and have no parent or Window");
        }
        for (const auto *ancestor = this; ancestor; ancestor = ancestor->parent) {
            if (ancestor == child.get()) {
                throw std::runtime_error("Recursive child insertion");
            }
        }
        children.insert(position, child);
        _init(*child, alignment, resource, overlap);
    }

    void Widget::_init(
        Widget &child,
        const Alignment alignment,
        const std::string &res,
        const bool overlap) {
        child.alignment = alignment;
        child.overlap = overlap;
        child.parent = this;
        child.pendingResource = res;
        if (window) {
            child.attachToWindow(*window);
            if (window->isVisible() && resource) {
                resizeChildren();
            }
        }
    }

    void Widget::attachToWindow(Window &targetWindow) {
        const std::vector<std::shared_ptr<Widget>> pendingChildren(children.begin(), children.end());
        window = &targetWindow;
        setFreezed(true);
        getStyle().addResource(*this, pendingResource);
        eventAttach();

        for (const auto &child : pendingChildren) {
            if (child->parent == this && !child->isAttached()) {
                child->attachToWindow(targetWindow);
            }
        }

        pendingResource.clear();
        setFreezed(false);
    }

    Window &Widget::getWindow() const {
        require([&] { return isAttached(); }, "Widget must be added to another widget before use");
        return *window;
    }

    Vector2DRenderer &Widget::getRenderer() const { return getWindow().getRenderer(); }

    NativeWindow &Widget::getNativeWindow() const { return getWindow().getNativeWindow(); }

    void Widget::releaseDrawingSession() {
        if ((drawingSession == INVALID_ID) && (overlayDrawingSession == INVALID_ID)) {
            return;
        }
        getRenderer().clearSession(drawingSession);
        getRenderer().clearSession(overlayDrawingSession);
        drawingSession = INVALID_ID;
        overlayDrawingSession = INVALID_ID;
    }

    void Widget::releaseDrawingSessions() {
        releaseDrawingSession();
        for (const auto &child : children) {
            child->releaseDrawingSessions();
        }
    }

    void Widget::unsubscribe(const unique_id id) { eventHandlers.unsubscribe(id); }

    void Widget::remove(const std::shared_ptr<Widget> &child) {
        const auto it = std::ranges::find(children, child);
        if (it != children.end()) {
            const auto removed = *it;
            if (removed->isAttached()) {
                removed->releaseDrawingSessions();
            }
            removed->parent = nullptr;
            children.erase(it);
            resizeChildren();
            if (removed->isAttached()) {
                removed->eventDetach();
            }
        }
        refresh();
    }

    void Widget::removeAll() {
        const auto removed = std::move(children);
        children.clear();
        for (const auto &child : removed) {
            if (child->isAttached()) {
                child->releaseDrawingSessions();
            }
            child->parent = nullptr;
            if (child->isAttached()) {
                child->eventDetach();
            }
        }
        refresh();
    }

    void Widget::eventAttach() { onAttach(); }

    void Widget::eventDetach() {
        if (window && (window->getFocusedWidget().get() == this)) {
            window->clearFocusedWidget();
        }
        eventHandlers.clear();
        releaseDrawingSession();
        const std::vector<std::shared_ptr<Widget>> descendants(children.begin(), children.end());
        for (const auto &child : descendants) {
            if (child->parent == this && child->isAttached()) {
                child->eventDetach();
            }
        }
        for (const auto &child : children) {
            child->parent = nullptr;
        }
        children.clear();
        onDetach();
        window = nullptr;
    }

    void Widget::eventAspectRatioChanged() {
        for (const auto &child : children) {
            child->eventAspectRatioChanged();
        }
    }

    void Widget::eventShow() {
        if (visible) {
            onShow();
            ctx().events.push(UIEvent::OnShow, id);
            for (const auto &child : children) {
                child->eventShow();
            }
            if (parent) {
                refresh();
            }
        }
    }

    void Widget::eventHide() {
        if (!isVisible()) {
            if (focused) {
                setFocus(false);
            }
            for (const auto &child : children) {
                child->eventHide();
            }
            releaseDrawingSession();
            onHide();
            ctx().events.push(UIEvent::OnHide, id);
        }
    }

    void Widget::eventEnable() {
        onEnable();
        ctx().events.push(UIEvent::OnEnable, id);
        for (const auto &child : children) {
            child->setEnabled();
        }
        refresh();
    }

    void Widget::eventDisable() {
        for (const auto &child : children) {
            child->setEnabled(false);
        }
        onDisable();
        ctx().events.push(UIEvent::OnDisable, id);
        refresh();
    }

    void Widget::eventMove(
        const float x,
        const float y) {
        const float diffX = rect.x - x;
        const float diffY = rect.y - y;
        rect.x = x;
        rect.y = y;
        for (const auto &w : children) {
            w->setPos(w->rect.x - diffX, w->rect.y - diffY);
        }
        if (parent) {
            parent->refresh();
        }
        onMove();
        ctx().events.push(UIEvent::OnMove, id);
        refresh();
    }

    void Widget::eventResize() {
        if (freezed) {
            return;
        }
        if (parent) {
            parent->resizeChildren();
        }
        resizeChildren();
        freezed = true;
        refresh();
        freezed = false;
        onResize();
        ctx().events.push(UIEvent::OnResize, id);
    }

    TextDirection Widget::getEffectiveLayoutDirection() const {
        if (layoutDirection != TextDirection::AUTO) {
            return layoutDirection;
        }
        if (parent) {
            return parent->getEffectiveLayoutDirection();
        }
        return Font::localeDirection(Locale::getLocale().empty() ? get_locale() : Locale::getLocale());
    }

    void Widget::setLayoutDirection(const TextDirection direction) {
        if (layoutDirection == direction) {
            return;
        }
        layoutDirection = direction;
        if (parent) {
            parent->resizeChildren();
        }
        eventResize();
        for (const auto &child : children) {
            child->eventResize();
        }
        refresh();
    }

    void Widget::resizeChildren() {
        if (!isAttached() || freezed) {
            return;
        }
        freezed = true;
        Rect r = getRect();

        getStyle().resize(*this, r, *resource);

        Rect clientRect = rect;

        clientRect.x += hborder + padding - childrenOffsetX;
        if (clientRect.width > (2 * hborder + 2 * padding)) {
            clientRect.width -= 2 * hborder + 2 * padding;
        } else {
            clientRect.width = 0;
        }
        clientRect.y += vborder + padding + childrenOffsetY;
        if (clientRect.height > (2 * vborder + 2 * padding)) {
            clientRect.height -= 2 * vborder + 2 * padding;
        } else {
            clientRect.height = 0;
        }
        if (pushed && moveChildrenOnPush) {
            clientRect.x += 1;
            clientRect.y -= 1;
        }
        Rect overlapRect = clientRect;
        auto it = children.begin();
        while (it != children.end()) {
            auto &child = *it;
            if (!includesChildInLayout(*child)) {
                ++it;
                continue;
            }
            Rect &area = child->overlap ? overlapRect : clientRect;
            if (area.width <= 0) {
                ++it;
                continue;
            }
            Rect childRect = child->getRect();
            if (child->requestedWidth > 0) {
                childRect.width = child->requestedWidth;
            }
            if (child->requestedHeight > 0) {
                childRect.height = child->requestedHeight;
            }
            if (childRect.width > (area.width)) {
                childRect.width = area.width;
            }
            if (!scrollChildren && (childRect.height > (area.height))) {
                childRect.height = area.height;
            }
            auto placement = child->alignment;
            if (getEffectiveLayoutDirection() == TextDirection::RTL) {
                switch (placement) {
                case Alignment::LEFT:
                    placement = Alignment::RIGHT;
                    break;
                case Alignment::RIGHT:
                    placement = Alignment::LEFT;
                    break;
                case Alignment::LEFTCENTER:
                    placement = Alignment::RIGHTCENTER;
                    break;
                case Alignment::RIGHTCENTER:
                    placement = Alignment::LEFTCENTER;
                    break;
                case Alignment::TOPLEFT:
                    placement = Alignment::TOPRIGHT;
                    break;
                case Alignment::TOPRIGHT:
                    placement = Alignment::TOPLEFT;
                    break;
                case Alignment::BOTTOMLEFT:
                    placement = Alignment::BOTTOMRIGHT;
                    break;
                case Alignment::BOTTOMRIGHT:
                    placement = Alignment::BOTTOMLEFT;
                    break;
                case Alignment::LEFTTOP:
                    placement = Alignment::RIGHTTOP;
                    break;
                case Alignment::RIGHTTOP:
                    placement = Alignment::LEFTTOP;
                    break;
                case Alignment::LEFTBOTTOM:
                    placement = Alignment::RIGHTBOTTOM;
                    break;
                case Alignment::RIGHTBOTTOM:
                    placement = Alignment::LEFTBOTTOM;
                    break;
                case Alignment::CORNERTOPLEFT:
                    placement = Alignment::CORNERTOPRIGHT;
                    break;
                case Alignment::CORNERTOPRIGHT:
                    placement = Alignment::CORNERTOPLEFT;
                    break;
                case Alignment::CORNERBOTTOMLEFT:
                    placement = Alignment::CORNERBOTTOMRIGHT;
                    break;
                case Alignment::CORNERBOTTOMRIGHT:
                    placement = Alignment::CORNERBOTTOMLEFT;
                    break;
                default:
                    break;
                }
            }
            switch (placement) {
            case Alignment::FILL:
                childRect = area;
                if (!child->overlap) {
                    area.width = 0;
                    area.height = 0;
                }
                break;
            case Alignment::CENTER:
                childRect.x = area.x + (area.width - childRect.width) / 2;
                childRect.y = area.y + (area.height - childRect.height) / 2;
                if (!child->overlap) {
                    area.width = 0;
                    area.height = 0;
                }
                break;
            case Alignment::VCENTER:
                childRect.x = area.x + (area.width - childRect.width) / 2;
                childRect.y = area.y;
                if (!child->overlap) {
                    childRect.height = area.height;
                    area.width = 0;
                }
                break;
            case Alignment::HCENTER:
                childRect.y = area.y + (area.height - childRect.height) / 2;
                childRect.x = area.x;
                if (!child->overlap) {
                    childRect.width = area.width;
                    area.width = 0;
                }
                break;
            case Alignment::BOTTOM:
                childRect.x = area.x;
                childRect.y = area.y;
                if (!child->overlap) {
                    area.y += (childRect.height);
                    childRect.width = area.width;
                    area.height = area.height - (childRect.height + 2 * padding);
                }
                break;
            case Alignment::LEFT:
                childRect.x = area.x;
                childRect.y = area.y;
                if (!child->overlap) {
                    area.x += childRect.width + 1;
                    childRect.height = area.height;
                    area.width -= childRect.width + 1;
                }
                break;
            case Alignment::TOP:
                childRect.x = area.x;
                childRect.y = area.y + (area.height - childRect.height);
                if (!child->overlap) {
                    area.height = area.height - (childRect.height + 2 * padding) - 1;
                    childRect.width = area.width;
                }
                break;
            case Alignment::RIGHT:
                childRect.x = area.x + (area.width - childRect.width);
                childRect.y = area.y;
                if (!child->overlap) {
                    childRect.height = area.height;
                    area.width = area.width - (childRect.width + 2 * padding) - 1;
                }
                break;
            case Alignment::BOTTOMCENTER:
                childRect.y = area.y;
                childRect.x = area.x + (area.width - childRect.width) / 2;
                if (!child->overlap) {
                    area.y += (childRect.height) + padding;
                    area.height -= childRect.height + 2 * padding;
                }
                break;
            case Alignment::TOPCENTER:
                childRect.y = area.y + (area.height - childRect.height);
                childRect.x = area.x + (area.width - childRect.width) / 2;
                if (!child->overlap) {
                    area.height = area.height - (childRect.height + 2 * padding) - 1;
                }
                break;
            case Alignment::LEFTCENTER:
                childRect.x = area.x;
                childRect.y = area.y + (area.height - childRect.height) / 2;
                if (!child->overlap) {
                    area.x += (childRect.width) + padding + 1;
                    area.width -= childRect.width + padding + 1;
                }
                break;
            case Alignment::RIGHTCENTER:
                childRect.x = area.x + (area.width - childRect.width);
                childRect.y = area.y + (area.height - childRect.height) / 2;
                if (!child->overlap) {
                    area.width = area.width - (childRect.width + 2 * padding) - 1;
                }
                break;
            case Alignment::BOTTOMLEFT:
                childRect.x = area.x;
                childRect.y = area.y;
                if (!child->overlap) {
                    area.y += (childRect.height) + padding;
                    area.height -= childRect.height + 2 * padding;
                }
                break;
            case Alignment::TOPLEFT:
                childRect.x = area.x;
                childRect.y = area.y + (area.height - childRect.height);
                if (!child->overlap) {
                    area.height = area.height - (childRect.height + 2 * padding) - 1;
                }
                break;
            case Alignment::TOPRIGHT:
                childRect.x = area.x + (area.width - childRect.width);
                childRect.y = area.y + (area.height - childRect.height);
                if (!child->overlap) {
                    area.height = area.height - (childRect.height + 2 * padding) - 1;
                }
                break;
            case Alignment::BOTTOMRIGHT:
                childRect.y = area.y;
                childRect.x = area.x + (area.width - childRect.width);
                if (!child->overlap) {
                    area.height -= childRect.height + 2 * padding;
                    area.y += (childRect.height) + padding;
                }
                break;
            case Alignment::LEFTBOTTOM:
                childRect.x = area.x;
                childRect.y = area.y;
                if (!child->overlap) {
                    area.x += childRect.width + padding + 1;
                    area.width -= childRect.width + padding + 1;
                }
                break;
            case Alignment::LEFTTOP:
                childRect.x = area.x;
                childRect.y = area.y + (area.height - childRect.height);
                if (!child->overlap) {
                    area.x += childRect.width + padding + 1;
                    area.width -= childRect.width + padding + 1;
                }
                break;
            case Alignment::RIGHTTOP:
                childRect.x = area.x + (area.width - childRect.width);
                childRect.y = area.y + (area.height - childRect.height);
                if (!child->overlap) {
                    area.width = area.width - (childRect.width + 2 * padding) - 1;
                }
                break;
            case Alignment::RIGHTBOTTOM:
                childRect.y = area.y;
                childRect.x = area.x + (area.width - childRect.width);
                if (!child->overlap) {
                    area.width = area.width - (childRect.width + 2 * padding) - 1;
                }
                break;
            case Alignment::CORNERBOTTOMLEFT:
                childRect.x = area.x;
                childRect.y = area.y;
                if (!child->overlap) {
                    area.y += (childRect.height) + padding;
                }
                break;
            case Alignment::CORNERTOPLEFT:
                childRect.x = area.x;
                childRect.y = area.y + (area.height - childRect.height);
                break;
            case Alignment::CORNERTOPRIGHT:
                childRect.x = area.x + (area.width - childRect.width);
                childRect.y = area.y + (area.height - childRect.height);
                break;
            case Alignment::CORNERBOTTOMRIGHT:
                childRect.y = area.y;
                childRect.x = area.x + (area.width - childRect.width);
                if (!child->overlap) {
                    area.y += (childRect.height) + padding;
                }
                break;
            default:
                break;
            }
            child->setLayoutRect(childRect);
            ++it;
        }
        freezed = false;
    }

    bool Widget::eventTextInput(const std::string &text) {
        if (!enabled) {
            return false;
        }
        if (onTextInput(text)) {
            return true;
        }
        ctx().events.push(UIEvent::OnTextInput, {text}, id);
        return false;
    }

    bool Widget::eventKeyDown(const KeyCode key) {
        if (!enabled || !isVisible()) {
            return false;
        }
        if (focused) {
            if (onKeyDown(key)) {
                return true;
            }
            ctx().events.push(UIEvent::OnKeyDown, {.key = key}, id);
        }
        return false;
    }

    bool Widget::eventKeyUp(const KeyCode key) {
        if (!enabled || !isVisible()) {
            return false;
        }
        if (focused) {
            if (onKeyUp(key)) {
                return true;
            }
            ctx().events.push(UIEvent::OnKeyUp, {.key = key}, id);
        }
        return false;
    }

    bool Widget::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (!enabled || !isVisible() || !rect.contains(x, y)) {
            return false;
        }
        pushed = true;
        if (redrawOnMouseEvent) {
            resizeChildren();
        }
        auto consumed = false;
        Widget *wfocus = nullptr;
        for (auto it = children.rbegin(); it != children.rend(); ++it) {
            const auto &w = *it;
            if (w->getRect().contains(x, y)) {
                consumed = w->eventMouseDown(button, x, y);
                wfocus = w.get();
                if (w->redrawOnMouseEvent) {
                    w->refresh();
                }
                if (consumed) {
                    break;
                }
            }
        }
        if ((wfocus != nullptr) && (wfocus->allowFocus)) {
            wfocus->setFocus();
        }
        if (redrawOnMouseEvent) {
            refresh();
        }
        if (!consumed) {
            if (allowFocus || focusChildrenOnBackgroundClick) {
                setFocus();
            }
            if (!onMouseDown(button, x, y)) {
                ctx().events.push(UIEvent::OnMouseDown, {.button = button, .x = x, .y = y}, id);
            }
            return consumeMouseEvent;
        }
        return consumed;
    }

    bool Widget::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (!enabled || !isVisible() || !rect.contains(x, y)) {
            return false;
        }
        pushed = false;
        if (redrawOnMouseEvent) {
            resizeChildren();
        }
        auto consumed = false;
        for (auto it = children.rbegin(); it != children.rend(); ++it) {
            const auto &w = *it;
            if ((!consumed && w->getRect().contains(x, y)) || w->isPushed()) {
                consumed |= w->eventMouseUp(button, x, y);
                if (w->redrawOnMouseEvent) {
                    w->refresh();
                }
            }
        }
        if (redrawOnMouseEvent) {
            refresh();
        }
        if (!consumed) {
            if (!onMouseUp(button, x, y)) {
                ctx().events.push(UIEvent::OnMouseUp, {.button = button, .x = x, .y = y}, id);
            }
            return consumeMouseEvent;
        }
        return consumed;
    }

    bool Widget::eventMouseMove(
        const uint32 B,
        const float x,
        const float y) {
        auto p = rect.contains(x, y);
        if (!isVisible() || !p) {
            clearMouseHover();
            return false;
        }
        auto consumed = false;
        for (auto it = children.rbegin(); it != children.rend(); ++it) {
            const auto &w = *it;
            p = !consumed && w->getRect().contains(x, y);
            if (!p) {
                w->clearMouseHover();
            } else if (
                !w->pointed && (w->redrawOnMouseMove || (w->isAttached() && w->getStyle().tracksMouseHover(*w)))) {
                w->pointed = true;
                w->refresh();
            }
            if (p) {
                consumed |= w->eventMouseMove(B, x, y);
            } else if (w->isPushed()) {
                w->setPushed(false);
                if (w->moveChildrenOnPush) {
                    w->resizeChildren();
                }
                w->refresh();
            }
        }
        if (redrawOnMouseMove && (pointed != p)) {
            refresh();
        }
        if (!consumed) {
            if (!onMouseMove(B, x, y)) {
                ctx().events.push(UIEvent::OnMouseMove, {.buttonsState = B, .x = x, .y = y}, id);
            }
            return consumeMouseEvent;
        }
        return consumed;
    }

    void Widget::clearMouseHover() {
        for (const auto &child : children) {
            child->clearMouseHover();
        }
        if (pointed) {
            pointed = false;
            eventMouseLeave();
            refresh();
        }
    }

    void Widget::eventMouseLeave() {
        onMouseLeave();
        ctx().events.push(UIEvent::OnMouseLeave, id);
    }

    void Widget::eventGotFocus() {
        onGotFocus();
        ctx().events.push(UIEvent::OnGotFocus, id);
    }

    void Widget::eventLostFocus() {
        onLostFocus();
        ctx().events.push(UIEvent::OnLostFocus, id);
    }

    void Widget::setTransparency(const float alpha) {
        transparency = alpha;
        refresh();
    }

    void Widget::setPadding(const float padding) {
        this->padding = padding;
        eventResize();
    }

    void Widget::setDrawBackground(const bool drawBackground) {
        this->drawBackground = drawBackground;
        refresh();
    }

    void Widget::setAlignment(const Alignment alignment) {
        this->alignment = alignment;
        eventResize();
    }

    void Widget::refresh() {
        if (freezed) {
            return;
        }
        dirty = true;
        for (const auto &w : children) {
            w->refresh();
        }
    }

    void Widget::setFont(const std::shared_ptr<Font> &font) {
        this->font = font;
        resizeChildren();
        refresh();
    }

    float Widget::getFontScale() const {
        if (fontScale > 0.0f) {
            return fontScale;
        }
        if (parent) {
            const auto parentFontScale = parent->getFontScale();
            if (parentFontScale > 0.0f) {
                return parentFontScale;
            }
        }
        return getWindow().getFontScale();
    }

    void Widget::setFontScale(const float fontScale) {
        this->fontScale = fontScale;
        resizeChildren();
        refresh();
    }

    void Widget::setGroupIndex(const int32 index) { groupIndex = index; }

    void Widget::setUserData(const std::any &data) {
        userData = data;
        ctx().events.push(UIEvent::OnUserDataChange, data, id);
    }

    bool Widget::isDrawBackground() const { return drawBackground; }

    Rect Widget::getChildrenRect() const { return childrenRect; }

    bool Widget::isPointed() const { return pointed; }

    float Widget::getAspectRatio() const { return getWindow().getAspectRatio(); }

    Style &Widget::getStyle() const {
        if (style) {
            return *style;
        }
        return getWindow().getStyle();
    }

    Alignment Widget::getAlignment() const { return alignment; }

    Widget::Type Widget::getType() const { return type; }

    bool Widget::isEnabled() const { return enabled; }

    bool Widget::isFocused() const { return focused; }

    Rect Widget::getScreenRect() const {
        auto result = getRect();
        const auto &windowRect = getWindow().getRect();
        result.x += windowRect.x;
        result.y += windowRect.y;
        return result;
    }

    const Rect &Widget::getRect() const { return rect; }

    void Widget::setRect(
        const float x,
        const float y,
        const float width,
        const float height) {
        setPos(x, y);
        setSize(width, height);
    }

    void Widget::setRect(const Rect &rect) { setRect(rect.x, rect.y, rect.width, rect.height); }

    bool Widget::isPushed() const { return pushed; }

    bool Widget::isFreezed() const { return freezed; }

    bool Widget::isRedrawOnMouseEvent() const { return redrawOnMouseEvent; }

    float Widget::getPadding() const { return padding; }

    float Widget::getVBorder() const { return vborder; }

    float Widget::getHBorder() const { return hborder; }

    void Widget::setVBorder(const float size) {
        vborder = size;
        if (!freezed) {
            resizeChildren();
        }
        refresh();
    }

    void Widget::setHBorder(const float size) {
        hborder = size;
        if (!freezed) {
            resizeChildren();
        }
        refresh();
    }

    void Widget::setChildrenOffset(
        const float x,
        const float y) {
        if ((childrenOffsetX == x) && (childrenOffsetY == y)) {
            return;
        }
        childrenOffsetX = x;
        childrenOffsetY = y;
        resizeChildren();
        refresh();
    }

    uint32 Widget::getGroupIndex() const { return groupIndex; }

    const std::string &Widget::getName() const { return name; }

    void Widget::setName(const std::string &name) { this->name = name; }

}
