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

module;

#include <unicode/uloc.h>
#include <unicode/ures.h>

module etabli.app.calendar_window;

import std;
import etabli.app.desktop_date_format;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.calendar;
import etabli.ui.floating_window;
import etabli.ui.panel;

namespace etabli {
    namespace {
        ui::FloatingWindowStyle windowStyle(const theme::Theme &appearance) {
            auto style = appearance.createWorkbenchWindowStyle();
            style.scrollStyle.reset();
            style.sideRailResource.clear();
            return style;
        }

        std::optional<std::chrono::year_month> readMonth(std::string_view value) {
            if (value.empty()) {
                return std::nullopt;
            }
            int monthIndex{};
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, monthIndex);
            constexpr auto minimum = (static_cast<int>(std::chrono::year::min()) + 1) * 12;
            constexpr auto maximum = static_cast<int>(std::chrono::year::max()) * 12;
            if (parsed.ec != std::errc{} || parsed.ptr != end || monthIndex < minimum || monthIndex >= maximum) {
                return std::nullopt;
            }
            const auto month = (monthIndex % 12 + 12) % 12;
            return std::chrono::year{(monthIndex - month) / 12} / std::chrono::month{static_cast<unsigned>(month + 1)};
        }
    }

    ui::CalendarLocale getCalendarLocale() {
        const auto &active = Locale::getLocale();
        const auto name = active.substr(0, active.find_first_of(".@"));
        ui::CalendarLocale locale{
            .months = {},
            .weekdays = {},
            .firstDay = std::chrono::Monday,
            .minimumDaysInFirstWeek = 4,
        };
        UErrorCode status = U_ZERO_ERROR;
        char likelyLocale[ULOC_FULLNAME_CAPACITY]{};
        char region[ULOC_COUNTRY_CAPACITY]{};
        uloc_addLikelySubtags(name.c_str(), likelyLocale, sizeof(likelyLocale), &status);
        uloc_getCountry(likelyLocale, region, sizeof(region), &status);
        if (U_SUCCESS(status)) {
            const auto open = [](UResourceBundle *bundle) {
                return std::unique_ptr<UResourceBundle, decltype(&ures_close)>{bundle, ures_close};
            };
            const auto data = open(ures_openDirect(nullptr, "supplementalData", &status));
            const auto weeks = open(ures_getByKey(data.get(), "weekData", nullptr, &status));
            if (U_SUCCESS(status)) {
                auto rules = open(ures_getByKey(weeks.get(), region, nullptr, &status));
                if (status == U_MISSING_RESOURCE_ERROR) {
                    status = U_ZERO_ERROR;
                    rules = open(ures_getByKey(weeks.get(), "001", nullptr, &status));
                }
                std::int32_t count{};
                const auto *values = ures_getIntVector(rules.get(), &count, &status);
                if (U_SUCCESS(status) && count >= 2 && values[1] >= 1 && values[1] <= 7) {
                    locale.firstDay = values[0] == 1 ? std::chrono::Sunday : std::chrono::Monday;
                    locale.minimumDaysInFirstWeek = static_cast<unsigned>(values[1]);
                }
            }
        }
        for (auto index = 0u; index < locale.months.size(); ++index) {
            locale.months[index] = _T(std::format("etabli_desktop_month_{}", index + 1));
        }
        for (auto index = 0u; index < locale.weekdays.size(); ++index) {
            locale.weekdays[index] = _T(std::format("etabli_desktop_weekday_short_{}", index));
        }
        return locale;
    }

    std::chrono::year_month_day getCalendarToday() {
        const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
        const auto local = desktopLocalTime(now);
        return std::chrono::year{local.tm_year + 1900} / std::chrono::month{static_cast<unsigned>(local.tm_mon + 1)} /
               std::chrono::day{static_cast<unsigned>(local.tm_mday)};
    }

    CalendarWindow::CalendarWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance,
        std::string_view savedMonth)
        : FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_calendar"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              windowStyle(appearance)},
          style{appearance.getCalendarStyle()},
          initialMonth{readMonth(savedMonth)} {}

    void CalendarWindow::onAttach() {
        FloatingWindow::onAttach();
        calendar = getContent().create<ui::Calendar>(
            style.panelResource,
            ui::Alignment::FILL,
            style,
            getCalendarLocale(),
            getCalendarToday(),
            initialMonth);
    }

    WindowState CalendarWindow::getState() const {
        const auto month = calendar->getMonth();
        const auto monthIndex = static_cast<int>(month.year()) * 12 + static_cast<int>(unsigned(month.month())) - 1;
        return {.rect = getRect(), .selection = std::to_string(monthIndex)};
    }
}
