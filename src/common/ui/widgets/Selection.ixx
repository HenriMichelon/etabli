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

export module etabli.ui.selection;

import std;
import etabli.context;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.types;
import etabli.window_event;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.style_resource;
import etabli.ui.uiresource;

export namespace etabli::ui {

    /**
     * Selection behavior
     */
    enum class SelectionMode {
        NONE,   //! Items can't be selected
        SINGLE, //! Only one item at a time can be selected
        MULTI,  //! Several items can be selected with SHIFT & CONTROL
    };

    struct ItemSelection {
        std::set<int32> indices;
        int32 anchor{-1};

        void replace(
            std::set<int32> updated,
            int32 count) {
            std::erase_if(updated, [count](int32 index) { return index < 0 || index >= count; });
            indices = std::move(updated);
            anchor = indices.empty() ? -1 : *indices.begin();
        }

        void select(
            int32 index,
            KeyModifiers modifiers) {
            if (index < 0 || !modifiers.ctrl) {
                indices.clear();
            }
            if (index < 0) {
                anchor = -1;
            } else if (modifiers.shift && anchor >= 0) {
                for (auto item = std::min(anchor, index); item <= std::max(anchor, index); ++item) {
                    indices.insert(item);
                }
            } else {
                if (!modifiers.ctrl || indices.erase(index) == 0) {
                    indices.insert(index);
                }
                anchor = index;
            }
        }

        void selectAll(int32 count) {
            for (int32 index = 0; index < count; ++index) {
                indices.insert(index);
            }
            if (anchor < 0 && count > 0) {
                anchor = 0;
            }
        }
    };

    /**
     * Selection highlight rectangle
     */
    class Selection : public Panel {
    public:
        Selection(bool outline = false) : Panel{SELECTION} { customDraw = outline; }

        void draw(
            UIResource &resource,
            Vector2DRenderer &renderer,
            bool stage) const override {
            if (stage) {
                const auto &style = static_cast<const StyleResource &>(resource);
                renderer.setPenColor(style.color);
                renderer.drawRoundedRect(getRect(), 0.0f, renderer.getPixelSize().y);
            }
        }
    };

    struct AreaSelection {
        Point2D start;
        std::set<int32> initial;
        std::shared_ptr<Selection> overlay;

        void begin(
            Widget &view,
            const std::string &resource,
            Point2D origin,
            const std::set<int32> &indices,
            bool additive) {
            start = origin;
            initial = additive ? indices : std::set<int32>{};
            overlay = std::make_shared<Selection>(true);
            overlay->setVisible(false);
            view.add(overlay, Alignment::NONE, resource, true);
            view.setPushed(true);
        }

        Rect update(
            Point2D pointer,
            const Rect &bounds) const {
            pointer.x = std::clamp(pointer.x, bounds.x, bounds.x + bounds.width);
            pointer.y = std::clamp(pointer.y, bounds.y, bounds.y + bounds.height);
            const Rect area{
                std::min(start.x, pointer.x),
                std::min(start.y, pointer.y),
                std::abs(start.x - pointer.x),
                std::abs(start.y - pointer.y)};
            overlay->setRect(area);
            overlay->setVisible(area.width > 0.0f && area.height > 0.0f);
            return area;
        }

        void end(Widget &view) {
            view.setPushed(false);
            view.remove(std::exchange(overlay, nullptr));
            initial.clear();
        }
    };
}