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

export module etabli.ui.display_layout;

import std;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.window_event;

export namespace etabli::ui {
    struct DisplayLayoutItem {
        Rect bounds;
        std::string label;
        bool enabled;
    };

    struct DisplayLayoutMove {
        std::size_t index;
        Point2D position;
    };

    class DisplayLayout : public Panel {
    public:
        inline static constexpr Event<std::size_t> OnSelect{};
        inline static constexpr Event<DisplayLayoutMove> OnMove{};

        DisplayLayout(
            std::string tileResource,
            std::string selectedResource);
        void setItems(
            std::vector<DisplayLayoutItem> displays,
            std::size_t selected);
        void select(std::size_t index);

    private:
        std::string tileResource;
        std::string selectedResource;
        std::vector<DisplayLayoutItem> displays;
        std::vector<std::shared_ptr<Widget>> tiles;
        std::vector<Rect> projected;
        std::size_t selection{};
        std::optional<std::size_t> dragging;
        Point2D anchor;
        Rect original;
        float projectionScale{1};

        void rebuildTiles();
        void project();
        void eventMove(
            float x,
            float y) override;
        void eventResize() override;
        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;
        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;
        bool eventMouseMove(
            uint32 buttons,
            float x,
            float y) override;
    };
}
