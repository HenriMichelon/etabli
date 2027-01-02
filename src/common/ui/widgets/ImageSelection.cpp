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

module etabli.ui.image_selection;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.resources.image;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.core;
import etabli.ui.image;
import etabli.ui.uiresource;
import etabli.window_event;

namespace etabli::ui {
    ImageSelection::ImageSelection(
        const etabli::Image &image,
        Color outline,
        std::optional<std::vector<Rect>> targets)
        : Image{
              image,
              false,
              false},
          outline{outline},
          targets{std::move(targets)} {
        customDraw = true;
        allowFocus = true;
        redrawOnMouseMove = true;
        setKeepAspectRatio();
    }

    Point2D ImageSelection::imagePosition(
        float x,
        float y) const {
        const auto bounds = getDrawingRect();
        return {
            std::clamp((x - bounds.x) / bounds.width, 0.0f, 1.0f),
            std::clamp((y - bounds.y) / bounds.height, 0.0f, 1.0f)};
    }

    void ImageSelection::updateSelection(
        float x,
        float y) {
        const auto bounds = getDrawingRect();
        std::optional<Rect> next;
        if (bounds.width > 0.0f && bounds.height > 0.0f) {
            const auto point = imagePosition(x, y);
            if (targets && bounds.contains(x, y)) {
                const auto hit = std::ranges::find_if(*targets, [point](const auto &item) {
                    return item.contains(point.x, point.y);
                });
                if (hit != targets->end()) {
                    next = *hit;
                }
            } else if (dragStart) {
                next = Rect{
                    std::min(dragStart->x, point.x),
                    std::min(dragStart->y, point.y),
                    std::abs(dragStart->x - point.x),
                    std::abs(dragStart->y - point.y)};
            }
        }
        if (selection != next) {
            selection = next;
            refresh();
        }
    }

    bool ImageSelection::eventMouseDown(
        MouseButton button,
        float x,
        float y) {
        if (button != MouseButton::left || !getDrawingRect().contains(x, y)) {
            return false;
        }
        setFocus();
        pressed = true;
        mouseMoveOnFocus = true;
        if (!targets) {
            dragStart = imagePosition(x, y);
        }
        updateSelection(x, y);
        return true;
    }

    bool ImageSelection::eventMouseUp(
        MouseButton button,
        float x,
        float y) {
        if (button != MouseButton::left || !pressed) {
            return false;
        }
        updateSelection(x, y);
        pressed = false;
        mouseMoveOnFocus = false;
        dragStart.reset();
        if (selection && selection->width > 0.0f && selection->height > 0.0f) {
            ctx().events.push(SELECTED, *selection, id);
        }
        if (!targets) {
            selection.reset();
            refresh();
        }
        return true;
    }

    bool ImageSelection::eventMouseMove(
        uint32 buttons,
        float x,
        float y) {
        if (pressed && !(buttons & static_cast<uint32>(MouseButton::left))) {
            pressed = false;
            mouseMoveOnFocus = false;
            dragStart.reset();
        }
        updateSelection(x, y);
        return getDrawingRect().contains(x, y) || pressed;
    }

    void ImageSelection::eventMouseLeave() {
        if (!dragStart) {
            selection.reset();
            refresh();
        }
        Image::eventMouseLeave();
    }

    void ImageSelection::draw(
        UIResource &,
        Vector2DRenderer &renderer,
        bool stage) const {
        if (!stage || !getImage()) {
            return;
        }
        const auto bounds = getDrawingRect();
        renderer.setPenColor(getColor());
        renderer.drawImage(bounds, *getImage());
        if (selection && selection->width > 0.0f && selection->height > 0.0f) {
            const Rect rect{
                bounds.x + selection->x * bounds.width,
                bounds.y + selection->y * bounds.height,
                selection->width * bounds.width,
                selection->height * bounds.height};
            const auto right = rect.x + rect.width;
            const auto top = rect.y + rect.height;
            const std::array corners{
                Point2D{rect.x, rect.y},
                Point2D{right, rect.y},
                Point2D{right, top},
                Point2D{rect.x, top}};
            const auto drawOutline = [&renderer, &corners](Color color, float width) {
                renderer.setPenColor(color);
                for (std::size_t edge = 0; edge < corners.size(); ++edge) {
                    renderer.drawLine(corners[edge], corners[(edge + 1) % corners.size()], width);
                }
            };
            const auto pixel = renderer.getPixelSize().y;
            drawOutline(Color{0.0f, 0.0f, 0.0f, 1.0f}, pixel * 4.0f);
            drawOutline(outline, pixel * 2.0f);
        }
    }
}
