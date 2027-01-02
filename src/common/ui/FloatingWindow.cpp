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

module etabli.ui.floating_window;

import std;
import etabli.ui.icon_theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.main_loop;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.icon_svg;
import etabli.ui.menu;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.grid;
import etabli.ui.grid_cell;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.value_select;
import etabli.ui.window_resize_bar;
import etabli.ui.window_title_bar;
import etabli.utils;
import etabli.window_backend;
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
        setModal(this->configuration.modal);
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

    void FloatingWindow::setTitle(std::string title) {
        if (configuration.title == title) {
            return;
        }
        configuration.title = std::move(title);
        if (titleBar) {
            titleBar->setTitle(configuration.title);
        }
        if (nativeFrame && isAttached()) {
            getNativeWindow().setTitle(configuration.title);
        }
    }

    void FloatingWindow::addTitleAction(
        const std::shared_ptr<Widget> &action,
        const std::string &resource) {
        titleBar->addAction(action, resource);
    }

    bool FloatingWindow::isFrameOutline(const Widget &widget) const { return frameOutline.get() == &widget; }

    void FloatingWindow::setTitleActions(
        FloatingWindowTitleActions actions,
        bool listView,
        const std::function<void(
            WindowDecorationAction,
            const Rect &)> &onAction) {
        titleActions = std::move(actions);
        const auto &style = *titleActions;
        nativeTitleActions = nativeFrame && getNativeWindow().setDecorationActions(
                                                listView,
                                                [self = weak_from_this(),
                                                 onAction,
                                                 height = style.fallbackHeight](WindowDecorationAction action, int x) {
                                                    if (const auto owner = self.lock(); owner && owner->isAttached()) {
                                                        const auto clientWidth = std::max(
                                                            1,
                                                            owner->getNativeWindow().getClientSize().width);
                                                        onAction(
                                                            action,
                                                            {
                                                                static_cast<float>(x) * owner->getWidth() /
                                                                    static_cast<float>(clientWidth),
                                                                owner->getHeight(),
                                                                height,
                                                                height,
                                                            });
                                                    }
                                                });
        if (nativeTitleActions) {
            return;
        }

        std::shared_ptr<Box> toolbar;
        if (nativeFrame) {
            toolbar = getContent().addAfter(
                std::make_shared<Box>(),
                nullptr,
                Alignment::TOP,
                std::format("height={}", style.fallbackHeight));
            toolbar->setDrawBackground(false);
        }

        const auto addAction =
            [&](WindowDecorationAction action, const char *icon, const std::string &label, float strokeWidth) {
                auto button = std::make_shared<Button>();
                if (toolbar) {
                    toolbar->addAfter(button, nullptr, Alignment::RIGHTCENTER, style.buttonResource);
                } else {
                    addTitleAction(button, style.buttonResource);
                }
                button->setName(label);
                auto glyph = button->create<IconSVG>(
                    style.iconResource,
                    Alignment::CENTER,
                    style.iconTheme->resolve(icon).string(),
                    strokeWidth);
                if (toolbar) {
                    glyph->setScale(style.iconScale);
                }
                sizeTitleActionIcon(glyph);
                subscribe(UIEvent::OnClick, button->id, [onAction, button, action](const auto &) {
                    onAction(action, button->getRect());
                });
                return std::pair{std::move(button), std::move(glyph)};
            };
        addAction(WindowDecorationAction::preferences, "window-preferences.svg", style.preferencesLabel, 0.0f);
        addAction(WindowDecorationAction::zoom, "zoom.svg", style.zoomLabel, 0.0f);
        std::tie(titleViewButton, titleViewGlyph) = addAction(
            WindowDecorationAction::toggleView,
            listView ? "view-icons.svg" : "view-list.svg",
            listView ? style.showIconsLabel : style.showListLabel,
            style.iconStrokeWidth);
    }

    void FloatingWindow::updateTitleActionView(bool listView) {
        if (nativeTitleActions) {
            getNativeWindow().updateDecorationListView(listView);
        } else if (titleViewButton && titleViewGlyph) {
            const auto &style = *titleActions;
            titleViewButton->setName(listView ? style.showIconsLabel : style.showListLabel);
            titleViewGlyph->setSVG(
                style.iconTheme->resolve(listView ? "view-icons.svg" : "view-list.svg").string(),
                style.iconStrokeWidth);
        }
    }

    void FloatingWindow::openViewPreferences(
        const Rect &anchor,
        FloatingWindowViewPreferences current,
        const std::function<void(const FloatingWindowViewPreferences &)> &apply) {
        if (const auto popup = viewPreferencesPopup.lock(); popup && !popup->isClosing()) {
            popup->close();
            viewPreferencesPopup.reset();
            return;
        }

        Locale::load("common");
        const auto &origin = getRect();
        const auto popup = std::make_shared<PopupMenu>(
            Rect{origin.x + anchor.x, origin.y + anchor.y, 0.0f, 0.0f},
            [checked = current.showHiddenFiles](MenuBox &menu) {
                const auto check = std::make_shared<CheckBox>();
                menu.addItem(_T("file_chooser_hidden"), "", "", "", check);
                check->setState(checked ? CheckWidget::CHECK : CheckWidget::UNCHECK);
                menu.addSeparator();
                menu.addItem(_T("window_view_reset"));
            },
            [self = weak_from_this(), current, apply](int32 index) {
                const auto owner = self.lock();
                if (!owner || !owner->isAttached() || owner->isClosing()) {
                    return;
                }
                if (index == 0) {
                    auto updated = current;
                    updated.showHiddenFiles = !current.showHiddenFiles;
                    apply(updated);
                } else if (index == 1) {
                    apply({});
                }
            });
        popup->inheritStyle(*this);
        viewPreferencesPopup = popup;
        getNativeWindow().addUiWindow(popup);
    }

    void FloatingWindow::sizeTitleActionIcon(const std::shared_ptr<Widget> &icon) const {
        if (titleBar) {
            titleBar->sizeControl(icon);
        }
    }

    void FloatingWindow::setFrameSummary(const std::string &summary) {
        if (resizeBar) {
            resizeBar->setSummary(summary);
        }
    }

    void FloatingWindow::onAttach() {
        setWidget(std::make_shared<Panel>(), style.frameResource);

        const auto customFrameRows = isResizable() ? 3 : 2;
        const auto layout = create<Grid>("style=FLAT", Alignment::FILL, nativeFrame ? 1 : customFrameRows, 1);
        layout->setDrawBackground(false);
        layout->setGridVisible(false);
        layout->setPadding(style.framePadding);
        layout->setResources({});

        if (!nativeFrame) {
            const auto titleCell = layout->getCell(0, 0);
            titleCell->setPadding(0.0f);
            titleCell->setDrawBackground(false);
            titleBar = titleCell->create<WindowTitleBar>(
                style.titleResource,
                Alignment::FILL,
                configuration.title,
                WindowTitleBarStyle{
                    .closeButtonResource = style.closeButtonResource,
                    .closeIconResource = style.closeIconResource,
                    .closeIcon = style.closeIcon,
                    .padding = style.titlePadding,
                    .controlsUsePixels = style.frameControlsUsePixels,
                });
            layout->setRowHeight(0, titleBar->getRequestedHeight());
            updateTitleColor();
            subscribe(WindowTitleBar::OnCloseRequested, titleBar->id, [this](const auto &event) {
                if (!event.payload || defaultKeyboardCloseEnabled) {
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
        if (style.scrollStyle) {
            scrollBar = sideRail->create<VScrollBar>(Alignment::FILL);
            scrollBar->setTabStop(false);
            scrollBar->setStep(1.0f);
            scrollBar->setResources(style.scrollStyle->trackResource, style.scrollStyle->thumbResource);
            if (const auto widthPixels = style.scrollStyle->widthPixels) {
                const auto updateWidth = [weak = std::weak_ptr{sideRail}, pixels = *widthPixels] {
                    if (const auto rail = weak.lock(); rail && rail->isAttached()) {
                        const auto width = static_cast<float>(pixels * rail->getRenderer().getPixelSize().x);
                        if (width > 0.0f && rail->getRequestedWidth() != width) {
                            rail->setWidth(width);
                        }
                    }
                };
                updateWidth();
                sideRail->subscribe(MainLoop::PROCESS, [updateWidth](const auto &) { updateWidth(); });
            }
        }

        content = body->create<Panel>(Alignment::FILL);
        content->setDrawBackground(false);

        if (!nativeFrame && isResizable()) {
            const auto resizeCell = layout->getCell(2, 0);
            resizeCell->setPadding(0.0f);
            resizeCell->setDrawBackground(false);
            resizeBar = resizeCell->create<WindowResizeBar>(
                Alignment::FILL,
                WindowResizeBarStyle{
                    .backgroundResource = style.resizeBarResource,
                    .gripResource = style.gripResource,
                    .gripIconResource = style.gripIconResource,
                    .gripIcon = style.gripIcon,
                    .summaryPadding = style.titlePadding,
                    .controlsUsePixels = style.frameControlsUsePixels,
                });
            layout->setRowHeight(2, resizeBar->getPreferredHeight());
            subscribe(
                WindowResizeBar::OnHeightChanged,
                resizeBar->id,
                [weak = std::weak_ptr{layout}](const auto &event) {
                    if (const auto grid = weak.lock()) {
                        grid->setRowHeight(2, event.payload);
                    }
                });
        }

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
            if (drag && drag->button == event.payload.button) {
                updateDrag(event.payload.x, event.payload.y);
                finishDrag();
                const auto &rect = getRect();
                onPointerMove(event.payload.x - rect.x, event.payload.y - rect.y);
            }
        });
    }

    void FloatingWindow::onDetach() {
        if (const auto popup = viewPreferencesPopup.lock()) {
            popup->close();
        }
        viewPreferencesPopup.reset();
        if (nativeTitleActions) {
            getNativeWindow().setDecorationActions(false, {});
            nativeTitleActions = false;
        }
        titleViewGlyph.reset();
        titleViewButton.reset();
        titleActions.reset();
        onLostFocus();
        titleBar.reset();
        frameOutline.reset();
        resizeBar.reset();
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
        if (button != MouseButton::left || drag) {
            return false;
        }
        if (nativeFrame) {
            return false;
        }
        const auto edges = getResizeEdges(x, y);
        if (edges == RESIZEABLE_NONE && !titleBar->getRect().contains(x, y)) {
            return false;
        }
        beginDrag(button, x, y, edges);
        setResizeCursor(getResizeCursor(x, y));
        return true;
    }

    bool FloatingWindow::beginAltDrag(
        MouseButton button,
        float x,
        float y) {
        if (nativeFrame || drag) {
            return false;
        }
        if (button == MouseButton::left) {
            beginDrag(button, x, y, RESIZEABLE_NONE);
            return true;
        }
        if (button != MouseButton::right || !isResizable()) {
            return false;
        }
        const auto horizontalEdge = x < getWidth() / 2 ? RESIZEABLE_LEFT : RESIZEABLE_RIGHT;
        const auto verticalEdge = y < getHeight() / 2 ? RESIZEABLE_BOTTOM : RESIZEABLE_TOP;
        beginDrag(button, x, y, horizontalEdge | verticalEdge);
        return true;
    }

    void FloatingWindow::beginDrag(
        MouseButton button,
        float x,
        float y,
        uint32 edges) {
        const auto rect = getRect();
        drag = FloatingWindowDrag{rect, {rect.x + x, rect.y + y}, edges, button};
    }

    void FloatingWindow::updateTitleColor() {
        if (titleBar) {
            const auto &color = hasFocus ? style.activeTitleColor : style.inactiveTitleColor;
            titleBar->setTitleColor(color.value_or(getStyle().getTextColor()));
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
        if (resizeBar && resizeBar->containsGrip(x, y)) {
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
        if (nativeFrame || !isResizable()) {
            return RESIZEABLE_NONE;
        }

        if (resizeBar && resizeBar->containsGrip(x, y)) {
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
