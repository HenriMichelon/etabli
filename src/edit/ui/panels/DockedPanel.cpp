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

module etabli.edit.ui.panel.docked;

import etabli.context;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.event;
import etabli.ui.line;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;

namespace etabli::edit {
    DockedPanel::DockedPanel(
        const Rect &rect,
        const Theme &theme,
        std::string title,
        const uint32 resizeBorder)
        : Window{rect},
          theme{theme},
          title{std::move(title)},
          resizeBorder{resizeBorder} {
        setResizeableBorders(resizeBorder);
    }

    void DockedPanel::onAttach() {
        setWidget(std::make_shared<ui::Panel>(), theme.INSET_CONTAINER, theme.COMPACT_PADDING);

        if (resizeBorder != RESIZEABLE_NONE) {
            const bool top = resizeBorder == RESIZEABLE_TOP;
            resizeGrip = create<ui::Widget>(top ? ui::Alignment::TOP : ui::Alignment::RIGHT);
            const auto resource = "color=" + to_string(theme.SEPARATOR_COLOR);
            const auto line = resizeGrip->create<ui::Line>(
                resource,
                top ? ui::Alignment::TOP : ui::Alignment::RIGHT,
                top ? ui::Line::HORIZ : ui::Line::VERT);
            const auto updateGrip = [this, top, line] {
                resizeGrip->setSize(top ? 0.0f : RESIZE_GRIP_SIZE / getAspectRatio(), top ? RESIZE_GRIP_SIZE : 0.0f);
                line->setSize(top ? 0.0f : 1.0f / getAspectRatio(), top ? 1.0f : 0.0f);
            };
            updateGrip();
            const auto windowId = getNativeWindow().id;
            subscribe(WindowEvent::RESIZED, [windowId, updateGrip](const auto &event) {
                if (event.windowId == windowId) {
                    updateGrip();
                }
            });
            subscribe(ui::UIEvent::OnMouseMove, windowId, [this](const auto &event) {
                const auto &[buttons, x, y] = event.payload;
                if ((buttons & static_cast<uint32>(MouseButton::left)) == 0) {
                    finishResize();
                }
                if (dragOffset && isVisible() && getResizeableBorders() != RESIZEABLE_NONE) {
                    resizeDrag(x, y);
                }
                const auto &rect = getRect();
                updateResizeCursor(isVisible() && (dragOffset || isOnResizeEdge(x - rect.x, y - rect.y)));
            });
            subscribe(MouseEvent::MOUSE_BUTTON_RELEASED, [this, windowId](const auto &event) {
                if (event.windowId == windowId && event.payload.button == MouseButton::left && dragOffset) {
                    finishResize();
                    updateResizeCursor(false);
                }
            });
        }

        if (!title.empty()) {
            const auto header = create<ui::Widget>(ui::Alignment::TOP);
            header->setSize(0.0f, 26.0f);
            header->create<ui::Text>(ui::Alignment::LEFTCENTER, title)->setTextColor(theme.SECONDARY_TEXT_COLOR);
            const auto divider = header->create<ui::HLine>(
                "color=" + to_string(theme.SEPARATOR_COLOR),
                ui::Alignment::BOTTOM);
            divider->setSize(0.0f, 1.0f);
        }
    }

    void DockedPanel::onDetach() {
        onHide();
        resizeGrip.reset();
        content.reset();
    }

    void DockedPanel::setContent(const std::shared_ptr<ui::Widget> &widget) {
        if (content) {
            remove(content);
        }
        content = add(widget, ui::Alignment::FILL);
    }

    void DockedPanel::setOnResize(ResizeCallback callback) { onResizeCallback = std::move(callback); }

    void DockedPanel::setOnResizeFinished(ResizeCallback callback) { onResizeFinishedCallback = std::move(callback); }

    void DockedPanel::onResize() {
        if (onResizeCallback) {
            onResizeCallback(*this);
        }
    }

    void DockedPanel::onHide() {
        dragOffset.reset();
        updateResizeCursor(false);
    }

    bool DockedPanel::onMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (button != MouseButton::left || !isOnResizeEdge(x, y)) {
            return false;
        }
        const bool top = resizeBorder == RESIZEABLE_TOP;
        dragStartSize = top ? getHeight() : getWidth();
        dragOffset = (top ? y : x) - dragStartSize;
        updateResizeCursor(true);
        return true;
    }

    bool DockedPanel::onMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (button != MouseButton::left || !dragOffset) {
            return false;
        }
        finishResize();
        updateResizeCursor(isOnResizeEdge(x, y));
        return true;
    }

    bool DockedPanel::isOnResizeEdge(
        const float x,
        const float y) const {
        if (getResizeableBorders() == RESIZEABLE_NONE || x < 0.0f || x > std::ceil(getWidth()) || y < 0.0f ||
            y > std::ceil(getHeight())) {
            return false;
        }
        const auto &grip = resizeGrip->getRect();
        return resizeBorder == RESIZEABLE_TOP ? y >= grip.y : x >= grip.x;
    }

    void DockedPanel::setResizeableBorders(const uint32 borders) {
        Window::setResizeableBorders(borders);
        if (borders == RESIZEABLE_NONE) {
            dragOffset.reset();
            updateResizeCursor(false);
        }
    }

    void DockedPanel::updateResizeCursor(const bool resize) {
        if (!isAttached()) {
            return;
        }
        auto &window = getNativeWindow();
        const auto owner = resizeCursorOwners.find(window.id);
        if (!resize) {
            if (owner != resizeCursorOwners.end() && owner->second == this) {
                resizeCursorOwners.erase(owner);
                window.setMouseCursor(MouseCursor::arrow);
            }
            return;
        }
        if (owner != resizeCursorOwners.end() && (owner->second == this || owner->second->dragOffset)) {
            return;
        }
        resizeCursorOwners.insert_or_assign(window.id, this);
        window.setMouseCursor(
            resizeBorder == RESIZEABLE_TOP ? MouseCursor::resizeVertical : MouseCursor::resizeHorizontal);
    }

    void DockedPanel::finishResize() {
        if (!dragOffset) {
            return;
        }
        dragOffset.reset();
        const auto size = resizeBorder == RESIZEABLE_TOP ? getHeight() : getWidth();
        if (size != dragStartSize && onResizeFinishedCallback) {
            onResizeFinishedCallback(*this);
        }
    }

    void DockedPanel::resizeDrag(
        const float x,
        const float y) {
        if (resizeBorder == RESIZEABLE_TOP) {
            setHeight(y - getRect().y - *dragOffset);
        } else {
            setWidth(x - getRect().x - *dragOffset);
        }
    }
}
