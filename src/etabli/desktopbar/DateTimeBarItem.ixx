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

export module etabli.app.date_time_bar_item;

import std;
import etabli.app.theme;
import etabli.ui.calendar_popup;
import etabli.window_event;
import etabli.resources.font;
import etabli.ui.panel;
import etabli.ui.text;

export namespace etabli {
    class DateTimeBarItem : public ui::Panel {
    public:
        DateTimeBarItem(
            const theme::Theme &appearance,
            std::string dateFormat,
            std::string timeFormat);

    protected:
        void onAttach() override;
        void onDetach() override;
        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;
        void eventAspectRatioChanged() override;

    private:
        const theme::Theme &appearance;
        std::string dateFormat;
        std::string timeFormat;
        std::shared_ptr<ui::Text> clock;
        std::optional<std::tuple<std::shared_ptr<Font>, float, float, TextDirection, std::string, std::size_t>>
            clockMetrics;
        std::optional<std::chrono::sys_seconds> displayedSecond;

        std::weak_ptr<ui::CalendarPopup> calendar;

        void openCalendar();
        void updateClock();
        void updateClockWidth(
            std::string_view effectiveDateFormat,
            std::string_view effectiveTimeFormat,
            std::size_t yearWidth);
    };
}
