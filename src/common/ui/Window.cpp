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

import etabli.utils;
import std;

import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.resources.font;
import etabli.ui.event;
import etabli.ui.panel;
import etabli.window_event;

namespace etabli::ui {

    Window::Window(
        const Rect &rect,
        const std::string &name)
        : name{name},
          rect{rect} {}

    const std::string &Window::getName() const { return name; }

    void Window::setName(const std::string &name) { this->name = name; }

    void Window::attach(NativeWindow *nativeWindow) {
        require([&] { return !isAttached(); }, "ui::Window must not be already attached to a manager");
        this->nativeWindow = nativeWindow;
    }

    void Window::close() {
        if (isAttached() && !closing) {
            closing = true;
            nativeWindow->removeUiWindow(shared_from_this());
        }
    }

    NativeWindow &Window::getNativeWindow() const {
        require([&] { return isAttached(); }, "ui::Window must be added to a native window before use");
        return *nativeWindow;
    }

    Vector2DRenderer &Window::getRenderer() const { return getNativeWindow().getUiRenderer(); }

    void Window::setModal(const bool modal) {
        if (this->modal == modal) {
            return;
        }
        this->modal = modal;
        refresh();
    }

    uint32 Window::draw(const uint32 layer) {
        if (closing || !isAttached() || !isVisible()) {
            return layer;
        }
        getRenderer().setTranslate({rect.x, rect.y});
        getRenderer().setTransparency(1.0f - transparency);
        return rootWidget->redraw(layer);
    }

    void Window::setFont(const std::shared_ptr<Font> &font) {
        this->font = font;
        refresh();
    }

    std::shared_ptr<Font> Window::getFont() const { return font ? font : defaultFont; }

    float Window::getFontScale() const {
        if (fontScale > 0.0f) {
            return fontScale;
        }
        return getNativeWindow().getUiDefaultFontScale();
    }

    void Window::setFontScale(const float fontScale) {
        this->fontScale = fontScale;
        refresh();
    }

    void Window::setWidget(
        std::shared_ptr<Widget> child,
        const std::string &resources,
        const float padding) {
        require(
            [&] { return isAttached(); },
            "ui::Window must be added to a native window before setting the main widget");
        if (child && child == rootWidget) {
            rootWidget->setPadding(padding);
            return;
        }
        if (child && (child->getParent() || child->isAttached())) {
            throw std::runtime_error("A Window root widget must have no parent or Window");
        }
        if (!child) {
            child = std::make_shared<Widget>();
        }
        child->pendingResource = resources;
        if (rootWidget) {
            clearFocusedWidget();
            rootWidget->eventDetach();
        }
        rootWidget = std::move(child);
        rootWidget->setFreezed(true);
        rootWidget->setPadding(padding);
        rootWidget->attachToWindow(*this);
        rootWidget->setPos(0, 0);
        rootWidget->setSize(getWidth(), getHeight());
    }

    void Window::setStyle(const std::shared_ptr<Style> &style) {
        this->style = style;
        refresh();
    }

    void Window::inheritStyle(const Window &other) {
        style = other.style;
        font = other.font;
        fontScale = other.fontScale;
        refresh();
    }

    void Window::setVisible(const bool isVisible) {
        visibilityChangedTo = isVisible;
        visibilityChanged = visible != isVisible;
    }

    void Window::hide() { setVisible(false); }

    void Window::show() { setVisible(true); }

    void Window::_eventAttach() {
        if (rect == RECT_FULLSCREEN) {
            rect.width = maxWidth;
            rect.height = maxHeight;
        }
        setWidget();
        if (rootWidget != nullptr) {
            rootWidget->resizeChildren();
        }
    }

    void Window::_eventDetach() {
        eventHandlers.clear();
        if (rootWidget) {
            rootWidget->eventDetach();
        }
        onDetach();
        rootWidget.reset();
        defaultFont.reset();
        nativeWindow = nullptr;
    }

    void Window::_eventAspectRatioChanged() const {
        if (rootWidget) {
            rootWidget->eventAspectRatioChanged();
            rootWidget->resizeChildren();
        }
        refresh();
    }

    void Window::_eventFontChanged() const {
        if (rootWidget) {
            rootWidget->resizeChildren();
        }
        refresh();
    }

    void Window::_eventShow() {
        if (rootWidget) {
            rootWidget->eventShow();
        }
        onShow();
        ctx().events.push(UIEvent::OnShow, id);
        refresh();
    }

    bool Window::_eventKeyDown(const Key &key) {
        if (!visible) {
            return false;
        }

        const auto focused = focusedWidget;
        if (focused && focused->isEnabled() && focused->isVisible()) {
            for (auto *widget = focused.get(); widget; widget = widget->getParent()) {
                if (widget->onShortcutKey(key, *focused)) {
                    refresh();
                    return true;
                }
            }
        }
        if (onShortcutKey(key)) {
            refresh();
            return true;
        }

        const auto K = key.code;
        bool consumed = false;
        if (focusedWidget) {
            consumed |= focusedWidget->eventKeyDown(K);
        }
        if (!consumed) {
            consumed |= onKeyDown(K);
        }
        if (!consumed && (K == KeyCode::tab)) {
            const auto shift = getNativeWindow().getInputModifiers().shift;
            consumed = cycleFocus(!shift);
        }
        if (!consumed) {
            ctx().events.push(UIEvent::OnKeyDown, {K}, id);
        }
        refresh();
        return consumed;
    }

    bool Window::_eventKeyUp(const KeyCode K) {
        if (!visible) {
            return false;
        }

        bool consumed = false;
        if (focusedWidget) {
            consumed |= focusedWidget->eventKeyUp(K);
        }
        if (!consumed) {
            consumed |= onKeyUp(K);
        }
        if (!consumed) {
            ctx().events.push(UIEvent::OnKeyUp, {K}, id);
        }
        refresh();
        return consumed;
    }

    bool Window::_eventTextInput(const std::string &text) {
        if (!visible) {
            return false;
        }
        bool consumed = false;
        if (focusedWidget) {
            const auto target = focusedWidget;
            if (!target->eventTextInput(text)) {
                onUnhandledTextInput(text);
            }
            consumed = true;
        }
        if (!consumed) {
            consumed = onTextInput(text);
        }
        if (!consumed) {
            ctx().events.push(UIEvent::OnTextInput, {text}, id);
        }
        refresh();
        return consumed;
    }

    bool Window::_eventMouseDown(
        const MouseButton B,
        const float X,
        const float Y) {
        if (!visible) {
            return false;
        }
        if (B == MouseButton::wheel && onMouseWheel(X, Y, true)) {
            return true;
        }
        bool consumed = false;
        if (rootWidget) {
            consumed = rootWidget->eventMouseDown(B, X, Y);
        }
        if (!consumed) {
            consumed |= onMouseDown(B, X, Y);
        }
        if (B != MouseButton::wheel) {
            onPointerClick(X, Y);
        }
        if (!consumed) {
            ctx().events.push(UIEvent::OnMouseDown, {.button = B, .x = X, .y = Y}, id);
        }
        return consumed;
    }

    bool Window::_eventMouseUp(
        const MouseButton B,
        const float X,
        const float Y) {
        if (!visible) {
            return false;
        }
        if (B == MouseButton::wheel && onMouseWheel(X, Y, false)) {
            return true;
        }
        bool consumed = false;
        if (rootWidget) {
            consumed = rootWidget->eventMouseUp(B, X, Y);
        }
        if (!consumed) {
            consumed |= onMouseUp(B, X, Y);
        }
        if (!consumed) {
            ctx().events.push(UIEvent::OnMouseUp, {.button = B, .x = X, .y = Y}, id);
        }
        return consumed;
    }

    void Window::clearMouseHover() {
        onPointerLeave();
        ctx().events.push(UIEvent::OnMouseLeave, id);
        if (rootWidget) {
            rootWidget->clearMouseHover();
        }
    }

    bool Window::_eventMouseMove(
        const uint32 B,
        const float X,
        const float Y) {
        if (!visible) {
            return false;
        }
        onPointerMove(X, Y);
        bool consumed = false;
        if ((focusedWidget != nullptr) && (focusedWidget->isMouseMoveOnFocus())) {
            consumed = focusedWidget->eventMouseMove(B, X, Y);
        } else if (rootWidget) {
            consumed = rootWidget->eventMouseMove(B, X, Y);
        }
        if (!consumed) {
            consumed |= onMouseMove(B, X, Y);
        }
        if (!consumed) {
            ctx().events.push(UIEvent::OnMouseMove, {.buttonsState = B, .x = X, .y = Y}, id);
        }
        return consumed;
    }

    void Window::refresh() const {
        if (rootWidget) {
            rootWidget->refresh();
        }
    }

    void Window::setFocusedWidget(const std::shared_ptr<Widget> &widget) {
        if (focusedWidget != widget) {
            const auto previous = focusedWidget;
            focusedWidget = widget;
            if (previous) {
                previous->setFocus(false);
            }
        }
        if (nativeWindow != nullptr) {
            nativeWindow->setUiFocusedWindow(shared_from_this());
        }
    }

    bool Window::focusNextWidget() const { return cycleFocus(true); }

    bool Window::focusPreviousWidget() const { return cycleFocus(false); }

    bool Window::cycleFocus(const bool forward) const {
        if (rootWidget == nullptr) {
            return false;
        }
        auto tabStops = std::vector<std::shared_ptr<Widget>>{};
        rootWidget->_collectTabStops(tabStops);
        if (tabStops.empty()) {
            return false;
        }
        const auto count = static_cast<int32>(tabStops.size());
        auto index = forward ? 0 : count - 1;
        if (focusedWidget != nullptr) {
            const auto it = std::ranges::find(tabStops, focusedWidget);
            if (it != tabStops.end()) {
                const auto current = static_cast<int32>(std::distance(tabStops.begin(), it));
                index = (current + (forward ? 1 : count - 1)) % count;
            }
        }
        tabStops[index]->setFocus();
        return true;
    }

    void Window::clearFocusedWidget() {
        if (focusedWidget == nullptr) {
            return;
        }
        const auto previous = focusedWidget;
        focusedWidget.reset();
        previous->setFocus(false);
    }

    Widget &Window::getWidget() const {
        require([&] { return isAttached(); }, "ui::Window not attached to a manager");
        return *rootWidget;
    }

    void Window::setRect(const Rect &newRect) {
        rect = newRect;
        rect.width = std::min(std::max(newRect.width, minWidth), maxWidth);
        rect.height = std::min(std::max(newRect.height, minHeight), maxHeight);
        _eventResize();
    }

    void Window::setHeight(const float height) {
        rect.height = std::min(std::max(height, minHeight), maxHeight);
        _eventResize();
    }

    void Window::setWidth(const float width) {
        rect.width = std::min(std::max(width, minWidth), maxWidth);
        _eventResize();
    }

    void Window::setPos(
        const float x,
        const float y) {
        rect.x = x;
        rect.y = y;
        _eventMove();
    }

    void Window::setPos(const Point2D &pos) {
        rect.x = pos.x;
        rect.y = pos.y;
        _eventMove();
    }

    void Window::setX(const float x) {
        rect.x = x;
        _eventMove();
    }

    void Window::setY(const float y) {
        rect.y = y;
        _eventMove();
    }

    Style &Window::getStyle() const {
        if (style) {
            return *style;
        }
        return getNativeWindow().getUiDefaultStyle();
    }

    void Window::setTransparency(const float alpha) {
        transparency = alpha;
        refresh();
    }

    void Window::_eventResize() {
        if (rootWidget) {
            rootWidget->setSize(rect.width, rect.height);
        }
        onResize();
        ctx().events.push(UIEvent::OnResize, id);
        refresh();
    }

    void Window::_eventMove() {
        if (rootWidget) {
            rootWidget->resizeChildren();
        }
        onMove();
        ctx().events.push(UIEvent::OnMove, id);
        refresh();
    }

    void Window::_eventHide() {
        if (rootWidget) {
            rootWidget->eventHide();
        }
        onHide();
        ctx().events.push(UIEvent::OnHide, id);
        refresh();
    }

    void Window::_eventGotFocus() {
        onGotFocus();
        ctx().events.push(UIEvent::OnGotFocus, id);
    }

    void Window::_eventLostFocus() {
        clearFocusedWidget();
        onLostFocus();
        ctx().events.push(UIEvent::OnLostFocus, id);
    }

    void Window::setMinimumSize(
        const float width,
        const float height) {
        minWidth = width;
        minHeight = height;
    }

    void Window::setMaximumSize(
        const float width,
        const float height) {
        maxWidth = width;
        maxHeight = height;
    }

    float Window::getAspectRatio() const { return getRenderer().getAspectRatio(); }

    void Window::unsubscribe(const unique_id id) { eventHandlers.unsubscribe(id); }
}
