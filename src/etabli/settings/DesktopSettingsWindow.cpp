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

module etabli.app.desktop_settings_window;

import std;
import etabli.app.desktop_date_format;
import etabli.app.events;
import etabli.app.settings_window;
import etabli.ui.form_window;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;

namespace etabli {
    DesktopSettingsWindow::DesktopSettingsWindow(
        Rect workspace,
        Rect rect,
        std::string dateFormat,
        std::string timeFormat,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_date_time_settings"),
              workspace,
              rect,
              appearance.getDesktopSettingsMinimumHeight(),
              appearance},
          dateFormat{std::move(dateFormat)},
          timeFormat{std::move(timeFormat)} {
        const auto now = desktopLocalTime(std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
        if (!formatDesktopDate(this->dateFormat, now)) {
            this->dateFormat = defaultDesktopDateFormat();
        }
        if (!formatDesktopTime(this->timeFormat, now)) {
            this->timeFormat = defaultDesktopTimeFormat;
        }
    }

    void DesktopSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        auto &content = getForm();
        const auto field = std::format("height={}", appearance.getSettingsFieldHeight());
        const auto addFormatField = [&](const char *label,
                                        const char *help,
                                        const char *invalid,
                                        std::string &value,
                                        auto formatter,
                                        const Event<std::string> &changed) {
            content.create<ui::Text>(ui::Alignment::TOP, _T(label));
            const auto input = content.create<ui::TextEdit>(field, ui::Alignment::TOP, value);
            content.create<ui::Text>(ui::Alignment::TOP, _T(help));
            const auto preview = content.create<ui::Text>(ui::Alignment::TOP);

            const auto update = [&value, formatter, &changed, invalid, preview](const std::string &format) {
                const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
                const auto formatted = formatter(format, desktopLocalTime(now));
                if (!formatted) {
                    preview->setText(_T(invalid));
                    return;
                }

                preview->setText(*formatted);
                if (value != format) {
                    value = format;
                    ctx().events.push(changed, value);
                }
            };
            update(value);
            subscribe(ui::UIEvent::OnTextChange, input->id, [update](const auto &event) {
                update(event.payload.text);
            });
        };
        addFormatField(
            "etabli_desktop_date_format",
            "etabli_desktop_date_help",
            "etabli_desktop_date_invalid",
            dateFormat,
            formatDesktopDate,
            DESKTOP_DATE_FORMAT_CHANGED);
        addFormatField(
            "etabli_desktop_time_format",
            "etabli_desktop_time_help",
            "etabli_desktop_time_invalid",
            timeFormat,
            formatDesktopTime,
            DESKTOP_TIME_FORMAT_CHANGED);
    }
}
