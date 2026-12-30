module etabli.ui.floating_window;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.grid;
import etabli.ui.grid_cell;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.resize_grip;
import etabli.ui.scroll_bar;
import etabli.ui.value_select;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;

namespace etabli::ui {
    namespace {
        Rect fitInWorkspace(const FloatingWindowConfiguration &configuration) {
            const auto &workspace = configuration.workspace;
            if (!(workspace.width > 0.0f && workspace.height > 0.0f)) {
                throw std::invalid_argument("Floating window workspace must have a positive size");
            }
            auto rect = configuration.initialRect;
            const auto minimumWidth = std::clamp(configuration.minimumWidth, 0.0f, workspace.width);
            const auto minimumHeight = std::clamp(configuration.minimumHeight, 0.0f, workspace.height);
            rect.width = std::clamp(rect.width, minimumWidth, workspace.width);
            rect.height = std::clamp(rect.height, minimumHeight, workspace.height);
            rect.x = std::clamp(rect.x, workspace.x, workspace.x + workspace.width - rect.width);
            rect.y = std::clamp(rect.y, workspace.y, workspace.y + workspace.height - rect.height);
            return rect;
        }
    }

    constinit const Event<> FloatingWindow::OnGeometryCommitted{};

    FloatingWindow::FloatingWindow(
        FloatingWindowConfiguration configuration,
        FloatingWindowStyle style)
        : Window{fitInWorkspace(configuration)},
          configuration{std::move(configuration)},
          style{std::move(style)} {
        const auto &workspace = this->configuration.workspace;
        setMinimumSize(
            std::clamp(this->configuration.minimumWidth, 0.0f, workspace.width),
            std::clamp(this->configuration.minimumHeight, 0.0f, workspace.height));
        setMaximumSize(workspace.width, workspace.height);
    }

    Panel &FloatingWindow::getContent() const {
        require([this] { return content != nullptr; }, "Attach the floating window before accessing its content");
        return *content;
    }

    Panel &FloatingWindow::getSideRail() const {
        require([this] { return sideRail != nullptr; }, "Attach the floating window before accessing its side rail");
        return *sideRail;
    }

    void FloatingWindow::addTitleAction(
        const std::shared_ptr<Widget> &action,
        const std::string &resource) {
        titleBar->addAfter(action, nullptr, Alignment::RIGHTCENTER, resource);
    }

    bool FloatingWindow::isFrameOutline(const Widget &widget) const { return frameOutline.get() == &widget; }

    void FloatingWindow::onAttach() {
        setWidget(std::make_shared<Panel>(), style.frameResource);

        const auto layout = create<Grid>("style=FLAT", Alignment::FILL, nativeFrame ? 1 : 2, 1);
        layout->setDrawBackground(false);
        layout->setGridVisible(false);
        layout->setPadding(style.framePadding);
        layout->setResources({});

        if (!nativeFrame) {
            const auto titleCell = layout->getCell(0, 0);
            titleCell->setPadding(0.0f);
            titleCell->setDrawBackground(false);
            titleBar = titleCell->create<Box>(style.titleResource, Alignment::FILL);
            titleBar->skipInvisibleChildren(true);
            layout->setRowHeight(0, titleBar->getRequestedHeight());
            titleBar->setPadding(style.titlePadding);
            const auto closeButton = titleBar->create<Button>(style.closeButtonResource, Alignment::LEFTCENTER);
            closeButton->setTabStop(false);
            closeButton->create<IconSVG>(style.closeIconResource, Alignment::CENTER, style.closeIcon);
            caption = titleBar->create<Text>(Alignment::LEFTCENTER, configuration.title);
            updateTitleColor();
            subscribe(UIEvent::OnClick, closeButton->id, [this](const auto &) { requestClose(); });
            subscribe(UIEvent::OnKeyDown, closeButton->id, [this](const auto &event) {
                if (defaultKeyboardCloseEnabled && event.payload.key == KeyCode::enter) {
                    requestClose();
                }
            });
        }

        const auto body = layout->getCell(nativeFrame ? 0 : 1, 0);
        body->setPadding(0.0f);
        body->setDrawBackground(false);
        sideRail = body->create<Panel>(style.sideRailResource, Alignment::RIGHT);
        sideRail->setDrawBackground(false);
        sideRail->skipInvisibleChildren(true);
        resizeGrip = sideRail->create<ResizeGrip>(style.gripResource, Alignment::BOTTOM);
        resizeGrip->create<IconSVG>(style.gripIconResource, Alignment::CENTER, style.gripIcon);
        if (nativeFrame) {
            resizeGrip->setVisible(getNativeWindow().canResizeFromBottomRight());
            subscribe(UIEvent::OnResize, id, [this](const auto &) {
                resizeGrip->setVisible(getNativeWindow().canResizeFromBottomRight());
            });
        }
        if (style.scrollStyle) {
            scrollBar = sideRail->create<VScrollBar>(Alignment::FILL);
            scrollBar->setTabStop(false);
            scrollBar->setStep(1.0f);
            scrollBar->setResources(style.scrollStyle->trackResource, style.scrollStyle->thumbResource);
        }

        content = body->create<Panel>(Alignment::FILL);
        content->setDrawBackground(false);

        if (!nativeFrame) {
            frameOutline = std::make_shared<Box>();
            frameOutline->setDrawBackground(false);
            add(frameOutline, Alignment::FILL, style.frameResource, true);
        }

        const auto windowId = getNativeWindow().id;
        subscribe(UIEvent::OnMouseMove, windowId, [this](const auto &event) {
            if (drag) {
                updateDrag(event.payload.x, event.payload.y);
            }
        });
        subscribe(UIEvent::OnMouseUp, windowId, [this](const auto &event) {
            if (drag) {
                updateDrag(event.payload.x, event.payload.y);
                finishDrag();
                const auto &rect = getRect();
                onPointerMove(event.payload.x - rect.x, event.payload.y - rect.y);
            }
        });
    }

    void FloatingWindow::onDetach() {
        onLostFocus();
        titleBar.reset();
        frameOutline.reset();
        caption.reset();
        resizeGrip.reset();
        content.reset();
        scrollBar.reset();
        sideRail.reset();
    }

    void FloatingWindow::onHide() { onLostFocus(); }

    void FloatingWindow::onGotFocus() {
        hasFocus = true;
        updateTitleColor();
    }

    void FloatingWindow::onLostFocus() {
        hasFocus = false;
        finishDrag();
        setResizeCursor(MouseCursor::arrow);
        updateTitleColor();
    }

    bool FloatingWindow::onKeyDown(KeyCode key) {
        if (!defaultKeyboardCloseEnabled || key != KeyCode::escape) {
            return false;
        }
        requestClose();
        return true;
    }

    bool FloatingWindow::onMouseDown(
        MouseButton button,
        float x,
        float y) {
        if (button != MouseButton::left) {
            return false;
        }
        if (nativeFrame) {
            return resizeGrip->isVisible() && resizeGrip->getRect().contains(x, y) &&
                   getNativeWindow().beginResizeFromBottomRight();
        }
        const auto edges = getResizeEdges(x, y);
        if (edges == RESIZEABLE_NONE && !titleBar->getRect().contains(x, y)) {
            return false;
        }
        const auto rect = getRect();
        drag = FloatingWindowDrag{rect, {rect.x + x, rect.y + y}, edges};
        setResizeCursor(getResizeCursor(x, y));
        return true;
    }

    void FloatingWindow::updateTitleColor() {
        if (caption) {
            const auto &color = hasFocus ? style.activeTitleColor : style.inactiveTitleColor;
            caption->setTextColor(color.value_or(getStyle().getTextColor()));
        }
    }

    void FloatingWindow::finishDrag() {
        if (drag && drag->initialRect != getRect()) {
            ctx().events.push(OnGeometryCommitted, id);
        }
        drag.reset();
    }

    void FloatingWindow::requestClose() const { ctx().events.push(UIEvent::OnClose, id); }

    void FloatingWindow::onPointerMove(
        float x,
        float y) {
        if (!drag) {
            setResizeCursor(getResizeCursor(x, y));
        }
    }

    void FloatingWindow::onPointerLeave() {
        if (!drag) {
            setResizeCursor(MouseCursor::arrow);
        }
    }

    void FloatingWindow::setResizeCursor(MouseCursor cursor) {
        if (cursor != resizeCursor) {
            getNativeWindow().setMouseCursor(cursor);
            resizeCursor = cursor;
        }
    }

    MouseCursor FloatingWindow::getResizeCursor(
        float x,
        float y) const {
        if (!Rect{0.0f, 0.0f, getWidth(), getHeight()}.contains(x, y)) {
            return MouseCursor::arrow;
        }
        if (resizeGrip && resizeGrip->isVisible() && resizeGrip->getRect().contains(x, y)) {
            return MouseCursor::resizeDiagonalNWSE;
        }
        if (getResizeEdges(x, y) & RESIZEABLE_TOP) {
            return MouseCursor::resizeVertical;
        }
        return MouseCursor::arrow;
    }

    uint32 FloatingWindow::getResizeEdges(
        float x,
        float y) const {
        if (nativeFrame) {
            return RESIZEABLE_NONE;
        }

        if (resizeGrip->getRect().contains(x, y)) {
            return RESIZEABLE_RIGHT | RESIZEABLE_BOTTOM;
        }
        uint32 edges = RESIZEABLE_NONE;
        if (x < style.resizeEdge) {
            edges |= RESIZEABLE_LEFT;
        } else if (x >= getWidth() - style.resizeEdge) {
            edges |= RESIZEABLE_RIGHT;
        }
        if (y < style.resizeEdge) {
            edges |= RESIZEABLE_BOTTOM;
        } else if (y >= getHeight() - style.resizeEdge) {
            edges |= RESIZEABLE_TOP;
        }
        return edges;
    }

    void FloatingWindow::updateDrag(
        float x,
        float y) {
        const auto &start = drag->initialRect;
        const auto &workspace = configuration.workspace;
        const auto dx = x - drag->pointer.x;
        const auto dy = y - drag->pointer.y;
        const auto maxX = workspace.x + workspace.width;
        const auto maxY = workspace.y + workspace.height;
        if (drag->edges == RESIZEABLE_NONE) {
            setPos(
                std::clamp(start.x + dx, workspace.x, maxX - start.width),
                std::clamp(start.y + dy, workspace.y, maxY - start.height));
            return;
        }

        auto left = start.x;
        auto right = start.x + start.width;
        auto bottom = start.y;
        auto top = start.y + start.height;
        if (drag->edges & RESIZEABLE_LEFT) {
            left = std::clamp(start.x + dx, workspace.x, right - getMinimumWidth());
        } else if (drag->edges & RESIZEABLE_RIGHT) {
            right = std::clamp(right + dx, left + getMinimumWidth(), maxX);
        }
        if (drag->edges & RESIZEABLE_BOTTOM) {
            bottom = std::clamp(start.y + dy, workspace.y, top - getMinimumHeight());
        } else if (drag->edges & RESIZEABLE_TOP) {
            top = std::clamp(top + dy, bottom + getMinimumHeight(), maxY);
        }
        setRect({left, bottom, right - left, top - bottom});
    }
}
