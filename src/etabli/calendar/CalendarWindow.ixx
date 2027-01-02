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

export module etabli.app.calendar_window;

import std;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.ui.calendar;
import etabli.ui.floating_window;

export namespace etabli {
    ui::CalendarLocale getCalendarLocale();
    std::chrono::year_month_day getCalendarToday();

    class CalendarWindow final : public ui::FloatingWindow {
    public:
        inline static const WindowStateKey STATE_KEY{"calendar", ""};

        CalendarWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance,
            std::string_view savedMonth);

        WindowState getState() const;
        const std::shared_ptr<ui::Calendar> &getCalendar() const { return calendar; }

    private:
        ui::CalendarStyle style;
        std::optional<std::chrono::year_month> initialMonth;
        std::shared_ptr<ui::Calendar> calendar;

        void onAttach() override;
    };
}
