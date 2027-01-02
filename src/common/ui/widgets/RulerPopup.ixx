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

export module etabli.ui.ruler_popup;

import std;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.panel;
import etabli.ui.popup;
import etabli.ui.ruler;
import etabli.window_event;

export namespace etabli::ui {
    struct RulerPopupStyle {
        float width;
        float height;
        std::string panelResource;
        float backgroundOpacity{1.0f};
    };

    class RulerPopup final : public Window {
    public:
        RulerPopup(
            Rect anchor,
            RulerPopupStyle style,
            std::string label,
            float minimum,
            float maximum,
            float value,
            float step,
            std::function<void(float)> onChange)
            : Window{RECT_FULLSCREEN},
              anchor{anchor},
              style{std::move(style)},
              label{std::move(label)},
              minimum{minimum},
              maximum{maximum},
              value{value},
              step{step},
              onChange{std::move(onChange)} {
            setModal(true);
        }

        void onAttach() override {
            getWidget().setDrawBackground(false);
            const auto left = anchor.x + (anchor.width - style.width) * 0.5f;
            const auto popup = getWidget().addPopup(std::make_shared<Popup>(left, anchor.y));
            popup->setConsumeMouseEvent(true);
            const auto panel = popup->create<Panel>(style.panelResource, Alignment::FILL);
            panel->setTransparency(style.backgroundOpacity);
            const auto ruler = panel->create<Ruler>(Alignment::FILL, Ruler::VERTICAL, minimum, maximum, value, step);
            ruler->setBackgroundColor(Color{0.0f, 0.0f, 0.0f, 0.0f});
            ruler->setName(label);
            popup->hangFromAnchor(style.width, style.height);
            subscribe(UIEvent::OnValueChange, ruler->id, [this](const EventMessage<UIEventValue> &event) {
                onChange(event.payload.value);
            });
        }

        bool onMouseDown(
            MouseButton button,
            float,
            float) override {
            if (button != MouseButton::wheel) {
                close();
            }
            return true;
        }

        bool onKeyDown(KeyCode key) override {
            if (key != KeyCode::escape) {
                return false;
            }
            close();
            return true;
        }

    private:
        Rect anchor;
        RulerPopupStyle style;
        std::string label;
        float minimum;
        float maximum;
        float value;
        float step;
        std::function<void(float)> onChange;
    };
}
