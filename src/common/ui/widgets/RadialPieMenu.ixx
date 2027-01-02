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

export module etabli.ui.radial_pie_menu;

import std;
import etabli.types;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.core;
import etabli.ui.uiresource;
import etabli.resources.svg;
import etabli.ui.popup;

export namespace etabli::ui {

    /**
     * %A modal radial selector of 2 to 8 widgets
     */
    class RadialPieMenu : public Popup {
    public:
        struct Entry {
            std::shared_ptr<Widget> widget;
            Point2D size{100.0f, 32.0f};
            std::optional<KeyCode> shortcut;
            std::string resource;
        };
        static constexpr std::size_t MIN_ENTRIES{2};
        static constexpr std::size_t MAX_ENTRIES{8};
        static constexpr float DEAD_ZONE{24.0f};

        RadialPieMenu(
            const Rect &area,
            Point2D center,
            std::vector<Entry> entries,
            std::optional<KeyCode> triggerKey = std::nullopt);

        const auto &getEntries() const { return entries; }

        auto getHoveredIndex() const { return hovered; }

        auto getSelectedIndex() const { return selected; }

        void setSelectedIndex(std::optional<std::size_t> index);

        void setCenterSVG(const std::shared_ptr<SVG> &svg);

        static Point2D direction(
            std::size_t index,
            std::size_t count);

        static std::optional<std::size_t> indexAt(
            const Point2D &offset,
            std::size_t count);

        void onAttach() override;

        void onLostFocus() override { setVisible(false); }

        bool onMouseMove(
            uint32,
            float x,
            float y) override;

        bool onMouseDown(
            MouseButton,
            float x,
            float y) override;

        bool onKeyDown(KeyCode) override;

        bool onKeyUp(KeyCode) override;

        void draw(
            UIResource &,
            Vector2DRenderer &,
            bool before) const override;

    protected:
        bool eventMouseMove(
            uint32 buttons,
            float x,
            float y) override {
            return isVisible() && onMouseMove(buttons, x, y);
        }

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override {
            return isVisible() && onMouseDown(button, x, y);
        }

        bool eventMouseUp(
            MouseButton,
            float,
            float) override {
            return isVisible();
        }

    private:
        Rect area;
        Point2D center;
        std::vector<Entry> entries;
        std::optional<KeyCode> triggerKey;
        std::optional<std::size_t> hovered;
        std::optional<std::size_t> selected;
        std::shared_ptr<SVG> centerSVG;
        bool released{false};
        void point(
            float x,
            float y);
        void setHovered(std::optional<std::size_t> index);
        void choose();
    };
}
