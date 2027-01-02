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

module etabli.app.date_time_bar_item;

import std;
import etabli.app.calendar_window;
import etabli.app.desktop_date_format;
import etabli.app.events;
import etabli.app.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.main_loop;
import etabli.renderers.vector_2d;
import etabli.resources.font;
import etabli.signal_manager;
import etabli.ui.alignment;
import etabli.ui.calendar;
import etabli.ui.calendar_popup;
import etabli.ui.panel;
import etabli.ui.core;
import etabli.ui.text;
import etabli.window_event;

namespace etabli {
    DateTimeBarItem::DateTimeBarItem(
        const theme::Theme &appearance,
        std::string dateFormat,
        std::string timeFormat)
        : appearance{appearance},
          dateFormat{std::move(dateFormat)},
          timeFormat{std::move(timeFormat)} {}

    void DateTimeBarItem::onAttach() {
        setDrawBackground(false);
        clock = create<ui::Text>(ui::Alignment::CENTER);
        clockMetrics.reset();
        displayedSecond.reset();
        subscribe(DESKTOP_DATE_FORMAT_CHANGED, [this](const auto &event) {
            dateFormat = event.payload;
            clockMetrics.reset();
            displayedSecond.reset();
            updateClock();
        });
        subscribe(DESKTOP_TIME_FORMAT_CHANGED, [this](const auto &event) {
            timeFormat = event.payload;
            clockMetrics.reset();
            displayedSecond.reset();
            updateClock();
        });
        subscribe(MainLoop::PROCESS, [this](const auto &) { updateClock(); });
        updateClock();
    }

    void DateTimeBarItem::onDetach() {
        if (const auto popup = calendar.lock()) {
            popup->close();
        }
    }

    bool DateTimeBarItem::eventMouseUp(
        MouseButton button,
        float x,
        float y) {
        const auto consumed = ui::Panel::eventMouseUp(button, x, y);
        if (button == MouseButton::left && isEnabled() && isVisible() && getRect().contains(x, y)) {
            openCalendar();
            return true;
        }
        return consumed;
    }

    void DateTimeBarItem::openCalendar() {
        if (const auto popup = calendar.lock(); popup && !popup->isClosing()) {
            return;
        }
        const auto &window = getWindow();
        auto &native = window.getNativeWindow();
        const auto anchor = getScreenRect();
        const auto style = appearance.getCalendarStyle();
        const auto nativeSurface = native.supportsLayerPopup();
        const auto popup = std::make_shared<ui::CalendarPopup>(
            anchor,
            style,
            getCalendarLocale(),
            getCalendarToday(),
            nativeSurface);
        popup->inheritStyle(window);
        calendar = popup;
        if (nativeSurface) {
            const auto pixel = window.getRenderer().getPixelSize();
            native.showLayerPopup(
                popup,
                anchor,
                {static_cast<int>(std::ceil(style.width / pixel.x)),
                 static_cast<int>(std::ceil(style.height / pixel.y))},
                pixel);
        } else {
            native.addUiWindow(popup);
        }
    }

    void DateTimeBarItem::eventAspectRatioChanged() {
        ui::Panel::eventAspectRatioChanged();
        clockMetrics.reset();
        displayedSecond.reset();
    }

    void DateTimeBarItem::updateClock() {
        const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
        if (displayedSecond == now) {
            return;
        }

        displayedSecond = now;
        const auto date = desktopLocalTime(now);
        auto effectiveDateFormat = dateFormat;
        auto formatted = formatDesktopDate(effectiveDateFormat, date);
        if (!formatted) {
            effectiveDateFormat = defaultDesktopDateFormat();
            formatted = formatDesktopDate(effectiveDateFormat, date);
        }
        auto effectiveTimeFormat = std::string_view{timeFormat};
        auto time = formatDesktopTime(effectiveTimeFormat, date);
        if (!time) {
            effectiveTimeFormat = defaultDesktopTimeFormat;
            time = formatDesktopTime(effectiveTimeFormat, date);
        }
        const auto text = std::format("{} {}", formatted.value_or(std::string{}), time.value_or(std::string{}));
        if (clock->getText() != text) {
            clock->setText(text);
        }
        updateClockWidth(effectiveDateFormat, effectiveTimeFormat, std::to_string(date.tm_year + 1900).size());
    }

    void DateTimeBarItem::updateClockWidth(
        std::string_view effectiveDateFormat,
        std::string_view effectiveTimeFormat,
        std::size_t yearWidth) {
        const auto font = clock->getFont();
        const auto scale = clock->getFontScale();
        const auto aspect = clock->getAspectRatio();
        const auto direction = clock->getEffectiveLayoutDirection();
        const auto metrics = std::tuple{font, scale, aspect, direction, Locale::getLocale(), yearWidth};
        if (clockMetrics == metrics) {
            return;
        }
        clockMetrics = metrics;

        auto width = 0.0f;
        for (const auto &part : desktopClockFormatParts(effectiveDateFormat, effectiveTimeFormat, yearWidth)) {
            auto widest = 0.0f;
            for (const auto &alternative : part) {
                float measuredWidth{}, measuredHeight{};
                font->getSize(alternative, scale, measuredWidth, measuredHeight, direction);
                widest = std::max(widest, measuredWidth);
            }
            width += widest;
        }
        float textWidth{}, textHeight{};
        clock->getSize(textWidth, textHeight);
        const auto labelWidth = std::max(width / aspect, textWidth);
        const auto padding = getPadding();
        const auto pixelWidth = getWindow().getRenderer().getPixelSize().x;
        setSize(labelWidth + 2 * (padding + getHBorder()) + pixelWidth, textHeight + 2 * (padding + getVBorder()));
        if (auto *parent = getParent()) {
            parent->resizeChildren();
        }
    }

}
