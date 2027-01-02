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

module etabli.ui.radial_pie_menu;

import etabli.context;
import std;
import etabli.ui.event;
import etabli.ui.core;
import etabli.ui.alignment;
import etabli.ui.style_resource;

namespace etabli::ui {

    static Color radialColor(
        const Style &style,
        const std::string &option,
        const Color &fallback) {
        const auto value = style.getOption(option);
        if (value.empty()) {
            return fallback;
        }
        const auto resource = StyleResource{"color=" + value};
        return resource.customColor ? resource.color : fallback;
    }

    static void validateCount(const std::size_t count) {
        if (count < RadialPieMenu::MIN_ENTRIES || count > RadialPieMenu::MAX_ENTRIES) {
            throw std::runtime_error("RadialPieMenu requires 2 to 8 entries");
        }
    }

    RadialPieMenu::RadialPieMenu(
        const Rect &area,
        Point2D center,
        std::vector<Entry> entries,
        std::optional<KeyCode> triggerKey)
        : Popup{
              area.x,
              area.y,
              RADIALPIEMENU},
          area{area},
          center{center},
          entries{std::move(entries)},
          triggerKey{triggerKey} {
        validateCount(this->entries.size());
        if (triggerKey == KeyCode::unknown || !std::isfinite(static_cast<float>(center.x)) ||
            !std::isfinite(static_cast<float>(center.y)) || !std::isfinite(area.x) || !std::isfinite(area.y) ||
            !std::isfinite(area.width) || !std::isfinite(area.height) || area.width <= 0.0f || area.height <= 0.0f) {
            throw std::runtime_error("RadialPieMenu requires a finite positive area and valid trigger key");
        }
        std::set<const Widget *> widgets;
        std::set<KeyCode> shortcuts;
        for (const auto &entry : this->entries) {
            if (!entry.widget || entry.widget->getParent() || !widgets.insert(entry.widget.get()).second) {
                throw std::runtime_error("RadialPieMenu entries require distinct unattached widgets");
            }
            const float width = entry.size.x, height = entry.size.y;
            if (!std::isfinite(width) || !std::isfinite(height) || width <= 0.0f || height <= 0.0f) {
                throw std::runtime_error("RadialPieMenu entry sizes must be finite and positive");
            }
            if (entry.shortcut && (*entry.shortcut == KeyCode::unknown || *entry.shortcut == KeyCode::escape ||
                                   entry.shortcut == triggerKey || !shortcuts.insert(*entry.shortcut).second)) {
                throw std::runtime_error("RadialPieMenu shortcuts must be distinct and unreserved");
            }
        }
        customDraw = true;
        allowFocus = true;
        consumeMouseEvent = true;
        mouseMoveOnFocus = true;
        drawBackground = false;
    }

    Point2D RadialPieMenu::direction(
        const std::size_t index,
        const std::size_t count) {
        validateCount(count);
        if (index >= count) {
            throw std::out_of_range("RadialPieMenu entry index");
        }
        const auto angle = std::numbers::pi_v<float> + 2.0f * std::numbers::pi_v<float> * index / count;
        return {std::cos(angle), std::sin(angle)};
    }

    std::optional<std::size_t> RadialPieMenu::indexAt(
        const Point2D &offset,
        const std::size_t count) {
        validateCount(count);
        const float x = offset.x, y = offset.y;
        if (!std::isfinite(x) || !std::isfinite(y) || x * x + y * y <= DEAD_ZONE * DEAD_ZONE) {
            return std::nullopt;
        }
        auto angle = std::atan2(y, x) - std::numbers::pi_v<float>;
        constexpr auto turn = 2.0f * std::numbers::pi_v<float>;
        angle = std::fmod(angle + turn, turn);
        return static_cast<std::size_t>(std::floor(angle / turn * count + 0.5f)) % count;
    }

    void RadialPieMenu::setSelectedIndex(const std::optional<std::size_t> index) {
        if (index && *index >= entries.size()) {
            throw std::out_of_range("RadialPieMenu selected index");
        }
        selected = index;
        refresh();
    }

    void RadialPieMenu::setCenterSVG(const std::shared_ptr<SVG> &svg) {
        centerSVG = svg;
        refresh();
    }

    void RadialPieMenu::onAttach() {
        setSize(area.width, area.height);
        if (!centerSVG) {
            centerSVG = std::make_shared<SVG>(
                R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="6"><circle cx="24" cy="24" r="19"/></svg>)");
        }
        const auto aspect = getWindow().getAspectRatio();
        float radius = 100.0f;
        // Ensure neighboring entry rectangles do not overlap, including diagonals.
        for (std::size_t i = 0; i < entries.size(); ++i) {
            for (std::size_t j = i + 1; j < entries.size(); ++j) {
                const auto firstDirection = direction(i, entries.size());
                const auto secondDirection = direction(j, entries.size());
                const auto dx = std::abs(firstDirection.x - secondDirection.x);
                const auto dy = std::abs(firstDirection.y - secondDirection.y);
                const auto rx = dx > 1e-5f
                                    ? (static_cast<float>(entries[i].size.x + entries[j].size.x) * 0.5f + 8.0f) / dx
                                    : std::numeric_limits<float>::infinity();
                const auto ry = dy > 1e-5f
                                    ? (static_cast<float>(entries[i].size.y + entries[j].size.y) * 0.5f + 8.0f) / dy
                                    : std::numeric_limits<float>::infinity();
                radius = std::max(radius, std::min(rx, ry));
            }
        }
        float left = DEAD_ZONE / aspect, right = left, bottom = DEAD_ZONE, top = bottom;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const auto dir = direction(i, entries.size());
            const float dx = dir.x, dy = dir.y;
            const float halfWidth = entries[i].size.x, halfHeight = entries[i].size.y;
            left = std::max(left, (-dx * radius + halfWidth * 0.5f) / aspect);
            right = std::max(right, (dx * radius + halfWidth * 0.5f) / aspect);
            bottom = std::max(bottom, -dy * radius + halfHeight * 0.5f);
            top = std::max(top, dy * radius + halfHeight * 0.5f);
        }
        center.x = area.width >= left + right
                       ? std::clamp(static_cast<float>(center.x), area.x + left, area.x + area.width - right)
                       : area.x + area.width * 0.5f;
        center.y = area.height >= bottom + top
                       ? std::clamp(static_cast<float>(center.y), area.y + bottom, area.y + area.height - top)
                       : area.y + area.height * 0.5f;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            auto &entry = entries[i];
            add(entry.widget, Alignment::NONE, entry.resource);
            entry.widget->setSize(static_cast<float>(entry.size.x) / aspect, entry.size.y);
            const auto dir = direction(i, entries.size());
            entry.widget->setPos(
                static_cast<float>(center.x) +
                    (static_cast<float>(dir.x) * radius - static_cast<float>(entry.size.x) * 0.5f) / aspect,
                static_cast<float>(center.y) + static_cast<float>(dir.y) * radius -
                    static_cast<float>(entry.size.y) * 0.5f);
        }
        setFocus();
    }

    void RadialPieMenu::setHovered(const std::optional<std::size_t> index) {
        if (hovered == index) {
            return;
        }
        hovered = index;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            entries[i].widget->setPushed(hovered == i);
            entries[i].widget->refresh();
        }
        refresh();
    }

    void RadialPieMenu::point(
        const float x,
        const float y) {
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].widget->isEnabled() && entries[i].widget->isVisible() &&
                entries[i].widget->getRect().contains(x, y)) {
                setHovered(i);
                return;
            }
        }
        auto index = indexAt(
            {(x - static_cast<float>(center.x)) * getWindow().getAspectRatio(), y - static_cast<float>(center.y)},
            entries.size());
        if (index && (!entries[*index].widget->isEnabled() || !entries[*index].widget->isVisible())) {
            index.reset();
        }
        setHovered(index);
    }

    void RadialPieMenu::choose() {
        if (hovered && entries[*hovered].widget->isEnabled() && entries[*hovered].widget->isVisible()) {
            ctx().events.push(
                UIEvent::OnSelectItem,
                {.index = static_cast<int32>(*hovered), .item = entries[*hovered].widget},
                id);
        }
        setVisible(false);
    }

    bool RadialPieMenu::onMouseMove(
        uint32,
        const float x,
        const float y) {
        point(x, y);
        return true;
    }

    bool RadialPieMenu::onMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::right) {
            setVisible(false);
        } else if (button == MouseButton::left) {
            point(x, y);
            choose();
        }
        return true;
    }

    bool RadialPieMenu::onKeyDown(const KeyCode key) {
        if (key == KeyCode::escape) {
            setVisible(false);
            return true;
        }
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].shortcut == key && entries[i].widget->isEnabled() && entries[i].widget->isVisible()) {
                setHovered(i);
                choose();
                return true;
            }
        }
        if (released && triggerKey == key) {
            choose();
        }
        return true;
    }

    bool RadialPieMenu::onKeyUp(const KeyCode key) {
        if (triggerKey == key) {
            released = true;
            if (hovered) {
                choose();
            }
        }
        return true;
    }

    void RadialPieMenu::draw(
        UIResource &,
        Vector2DRenderer &renderer,
        const bool before) const {
        if (before) {
            if (centerSVG) {
                const auto aspect = renderer.getAspectRatio();
                renderer.setPenColor(radialColor(getStyle(), "color_shadow_dark", Color{0.1f, 0.1f, 0.1f, 1.0f}));
                renderer.drawSVG(
                    *centerSVG,
                    {center.x - DEAD_ZONE / aspect, center.y - DEAD_ZONE, 2.0f * DEAD_ZONE / aspect, 2.0f * DEAD_ZONE});
            }
            return;
        }
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const auto &rect = entries[i].widget->getRect();
            if (!entries[i].widget->isVisible()) {
                continue;
            }
            if (hovered == i) {
                renderer.setPenColor(radialColor(getStyle(), "color_focus", Color{0.4f, 0.5f, 0.7f, 1.0f}));
                renderer.drawRoundedRect(rect, 3.0f, 2.0f);
            }
            if (selected == i) {
                renderer.setPenColor(radialColor(getStyle(), "color_selected", Color{0.4f, 0.5f, 0.7f, 1.0f}));
                renderer.drawLine({rect.x + 4.0f, rect.y + 2.0f}, {rect.x + rect.width - 4.0f, rect.y + 2.0f}, 2.0f);
            }
        }
    }
}
