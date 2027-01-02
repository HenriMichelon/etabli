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

module etabli.ui.display_layout;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.window_event;

namespace etabli::ui {
    DisplayLayout::DisplayLayout(
        std::string tileResource,
        std::string selectedResource)
        : tileResource{std::move(tileResource)},
          selectedResource{std::move(selectedResource)} {}

    void DisplayLayout::setItems(
        std::vector<DisplayLayoutItem> items,
        std::size_t selected) {
        displays = std::move(items);
        selection = selected;
        dragging.reset();
        rebuildTiles();
    }

    void DisplayLayout::select(std::size_t index) {
        if (selection != index) {
            selection = index;
            rebuildTiles();
        }
    }

    void DisplayLayout::rebuildTiles() {
        for (const auto &tile : tiles) {
            remove(tile);
        }
        tiles.clear();
        projected.resize(displays.size());
        for (std::size_t i = 0; i < displays.size(); ++i) {
            auto tile = create<Panel>(i == selection ? selectedResource : tileResource, Alignment::NONE);
            tile->create<Text>(Alignment::CENTER, displays[i].label);
            tile->setEnabled(displays[i].enabled);
            tiles.push_back(std::move(tile));
        }
        project();
    }

    void DisplayLayout::project() {
        if (displays.empty() || getWidth() <= 0 || getHeight() <= 0) {
            return;
        }
        auto bounds = displays.front().bounds;
        float right = bounds.x + bounds.width;
        float bottom = bounds.y + bounds.height;
        for (const auto &display : displays) {
            bounds.x = std::min(bounds.x, display.bounds.x);
            bounds.y = std::min(bounds.y, display.bounds.y);
            right = std::max(right, display.bounds.x + display.bounds.width);
            bottom = std::max(bottom, display.bounds.y + display.bounds.height);
        }
        bounds.width = std::max(1.0f, right - bounds.x);
        bounds.height = std::max(1.0f, bottom - bounds.y);
        projectionScale = std::min(getWidth() / bounds.width, getHeight() / bounds.height) * 0.85f;
        const auto area = getRect();
        const auto left = area.x + (area.width - bounds.width * projectionScale) / 2;
        const auto top = area.y + (area.height + bounds.height * projectionScale) / 2;
        for (std::size_t i = 0; i < displays.size(); ++i) {
            const auto &rect = displays[i].bounds;
            projected[i] = {
                left + (rect.x - bounds.x) * projectionScale,
                top - (rect.y + rect.height - bounds.y) * projectionScale,
                rect.width * projectionScale,
                rect.height * projectionScale};
            tiles[i]->setRect(projected[i]);
        }
    }

    void DisplayLayout::eventMove(
        float x,
        float y) {
        Panel::eventMove(x, y);
        project();
    }

    void DisplayLayout::eventResize() {
        Panel::eventResize();
        project();
    }

    bool DisplayLayout::eventMouseDown(
        MouseButton button,
        float x,
        float y) {
        if (button != MouseButton::left || !isEnabled()) {
            return false;
        }
        for (std::size_t i = projected.size(); i > 0; --i) {
            const auto index = i - 1;
            if (projected[index].contains(x, y)) {
                select(index);
                dragging = index;
                anchor = {x, y};
                original = projected[index];
                ctx().events.push(OnSelect, index, id);
                return true;
            }
        }
        return false;
    }

    bool DisplayLayout::eventMouseMove(
        uint32 buttons,
        float x,
        float y) {
        if (!dragging || !(buttons & static_cast<uint32>(MouseButton::left))) {
            if (dragging) {
                dragging.reset();
                project();
            }
            return false;
        }
        auto preview = original;
        preview.x += x - anchor.x;
        preview.y += y - anchor.y;
        tiles[*dragging]->setRect(preview);
        return true;
    }

    bool DisplayLayout::eventMouseUp(
        MouseButton button,
        float x,
        float y) {
        if (button != MouseButton::left || !dragging) {
            return false;
        }
        const auto index = *std::exchange(dragging, std::nullopt);
        auto &bounds = displays[index].bounds;
        const Point2D position{
            std::round(bounds.x + (x - anchor.x) / projectionScale),
            std::round(bounds.y - (y - anchor.y) / projectionScale)};
        if (position.x != bounds.x || position.y != bounds.y) {
            bounds.x = position.x;
            bounds.y = position.y;
            ctx().events.push(OnMove, {.index = index, .position = position}, id);
        }
        project();
        return true;
    }
}
