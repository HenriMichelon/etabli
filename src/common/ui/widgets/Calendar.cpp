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

module etabli.ui.calendar;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.grid;
import etabli.ui.grid_cell;
import etabli.ui.icon;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;

namespace etabli::ui {
    namespace {
        using namespace std::chrono;

        sys_days startOfWeek(
            sys_days date,
            weekday firstDay) {
            return date - (weekday{date} - firstDay);
        }
    }

    Calendar::Calendar(
        CalendarStyle style,
        CalendarLocale locale,
        std::chrono::year_month_day today,
        std::optional<std::chrono::year_month> initialMonth)
        : style{std::move(style)},
          locale{std::move(locale)},
          today{today},
          month{initialMonth.value_or(today.year() / today.month())} {}

    void Calendar::onAttach() {
        const auto grid = create<Grid>(Alignment::FILL, 8, 8);
        grid->setDrawBackground(false);
        grid->setGridVisible(false);
        grid->merge(0, 1, 1, 2);
        grid->merge(0, 5, 1, 2);
        for (const auto &cell : grid->getCells()) {
            cell->setPadding(style.cellPadding);
            cell->setDrawBackground(false);
        }

        const auto addNavigation = [this, &grid](unsigned column, const std::string &path, months offset) {
            const auto button = grid->getCell(0, column)->create<Button>(Alignment::FILL);
            const auto icon = button
                                  ->create<IconSVG>(style.iconResource, Alignment::CENTER, path, style.iconStrokeWidth);
            icon->setScale(style.iconScale);
            subscribe(UIEvent::OnClick, button->id, [this, offset](const auto &) { changeMonth(offset); });
        };
        addNavigation(0, style.previousIcon, months{-1});
        monthLabel = grid->getCell(0, 1)->create<Text>(Alignment::CENTER);
        addNavigation(3, style.nextIcon, months{1});
        addNavigation(4, style.previousIcon, months{-12});
        yearLabel = grid->getCell(0, 5)->create<Text>(Alignment::CENTER);
        addNavigation(7, style.nextIcon, months{12});

        for (auto column = 0u; column < locale.weekdays.size(); ++column) {
            const auto weekday = locale.firstDay + days{static_cast<int>(column)};
            grid->getCell(1, column + 1)->create<Text>(Alignment::CENTER, locale.weekdays[weekday.c_encoding()]);
        }
        for (auto row = 0u; row < weekLabels.size(); ++row) {
            weekLabels[row] = grid->getCell(row + 2, 0)->create<Text>(Alignment::CENTER);
            for (auto column = 0u; column < locale.weekdays.size(); ++column) {
                const auto index = row * locale.weekdays.size() + column;
                const auto cell = grid->getCell(row + 2, column + 1);
                dayHighlights[index] = cell->create<Panel>(style.todayResource, Alignment::FILL);
                dayLabels[index] = dayHighlights[index]->create<Text>(Alignment::CENTER);
            }
        }
        updateLabels();
    }

    void Calendar::changeMonth(std::chrono::months offset) {
        const auto next = month + offset;
        if (next.year() > year::min() && next.year() < year::max()) {
            month = next;
            updateLabels();
            ctx().events.push(ON_MONTH_CHANGED, id);
        }
    }

    std::chrono::sys_days Calendar::firstWeek(std::chrono::year year) const {
        return startOfWeek(sys_days{year / January / locale.minimumDaysInFirstWeek}, locale.firstDay);
    }

    void Calendar::updateLabels() {
        monthLabel->setText(locale.months[unsigned(month.month()) - 1]);
        yearLabel->setText(std::to_string(int(month.year())));
        const auto firstDate = startOfWeek(sys_days{month / 1}, locale.firstDay);
        for (auto row = 0u; row < weekLabels.size(); ++row) {
            const auto week = firstDate + weeks{static_cast<int>(row)};
            const auto year = month.year();
            auto first = firstWeek(year);
            if (week < first) {
                first = firstWeek(year - years{1});
            } else if (const auto next = firstWeek(year + years{1}); week >= next) {
                first = next;
            }
            weekLabels[row]->setText(std::to_string((week - first) / weeks{1} + 1));
        }
        for (auto index = 0u; index < dayLabels.size(); ++index) {
            const auto date = year_month_day{firstDate + days{static_cast<int>(index)}};
            dayHighlights[index]->setDrawBackground(date == today);
            dayLabels[index]->setText(std::to_string(unsigned(date.day())));
            dayLabels[index]->setEnabled(date.month() == month.month() || date == today);
        }
    }
}
