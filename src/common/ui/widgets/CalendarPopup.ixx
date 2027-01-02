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

export module etabli.ui.calendar_popup;

import std;
import etabli.geometry_2d;
import etabli.ui.alignment;
import etabli.ui.calendar;
import etabli.ui.core;
import etabli.ui.popup;
import etabli.window_event;

export namespace etabli::ui {
    class CalendarPopup final : public Window {
    public:
        CalendarPopup(
            Rect anchor,
            CalendarStyle style,
            CalendarLocale locale,
            std::chrono::year_month_day today,
            bool nativeSurface)
            : Window{RECT_FULLSCREEN},
              anchor{anchor},
              style{std::move(style)},
              locale{std::move(locale)},
              today{today},
              nativeSurface{nativeSurface} {
            setModal(true);
        }

        void onAttach() override {
            getWidget().setDrawBackground(false);
            if (nativeSurface) {
                create<Calendar>(style.panelResource, Alignment::FILL, style, locale, today)
                    ->setConsumeMouseEvent(true);
                return;
            }

            const auto left = anchor.x + (anchor.width - style.width) * 0.5f;
            const auto popup = getWidget().addPopup(std::make_shared<Popup>(left, anchor.y));
            popup->setConsumeMouseEvent(true);
            popup->create<Calendar>(style.panelResource, Alignment::FILL, style, locale, today);
            popup->hangFromAnchor(style.width, style.height);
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
            if (key == KeyCode::escape) {
                close();
                return true;
            }
            return false;
        }

    private:
        Rect anchor;
        CalendarStyle style;
        CalendarLocale locale;
        std::chrono::year_month_day today;
        bool nativeSurface;
    };
}
