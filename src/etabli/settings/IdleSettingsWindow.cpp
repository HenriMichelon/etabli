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

module etabli.app.idle_settings_window;

import std;
import etabli.app.settings_window;
import etabli.ui.form_window;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.platform.wayland.display_settings;
import etabli.timer;
import etabli.timers;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.text;

namespace etabli {
    namespace {
        constexpr std::array<std::uint32_t, 9> delays{0, 1, 2, 5, 10, 15, 30, 60, 120};

        std::string delayLabel(std::uint32_t value) {
            return value ? std::vformat(_T("etabli_idle_minutes"), std::make_format_args(value))
                         : _T("etabli_idle_never");
        }
    }

    IdleSettingsWindow::IdleSettingsWindow(
        std::string title,
        Rect workspace,
        Rect rect,
        std::initializer_list<IdleSettingsField> fields,
        const theme::Theme &appearance)
        : SettingsWindow{
              std::move(title),
              workspace,
              rect,
              appearance.getIdleSettingsMinimumHeight(fields.size()),
              appearance},
          fields(fields) {
        setMinimumSize(
            std::min(workspace.width, appearance.getIdleSettingsMinimumWidth()),
            std::min(workspace.height, appearance.getIdleSettingsMinimumHeight(fields.size())));
    }

    void IdleSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        for (const auto &field : fields) {
            const auto row = createLabeledFormRow(
                appearance.getSettingsFieldHeight(),
                appearance.getIdleSettingsLabelWidth(),
                _T(field.label));
            auto control = row->create<ui::DropDownList>(ui::Alignment::FILL);
            if (field.delay) {
                for (const auto delay : delays) {
                    control->addItem(delayLabel(delay));
                }
            } else {
                control->setItems({_T("etabli_idle_disabled"), _T("etabli_idle_enabled")});
            }
            control->setEnabled(false);
            subscribe(ui::UIEvent::OnSelectItem, control->id, [this, field](const auto &event) {
                const auto index = static_cast<std::size_t>(event.payload.index);
                if (field.delay && index < delays.size()) {
                    connection.setIdleSetting(field.key, delays[index]);
                } else if (!field.delay && index < 2) {
                    connection.setIdleSetting(field.key, static_cast<std::uint32_t>(index));
                }
            });
            controls.push_back(std::move(control));
        }
        poll();
    }

    void IdleSettingsWindow::onDetach() {
        if (pollTimer) {
            pollTimer->stop();
            pollTimer.reset();
        }
        controls.clear();
        SettingsWindow::onDetach();
    }

    void IdleSettingsWindow::poll() {
        connection.pollIdleSettings();
        for (std::size_t index = 0; index < fields.size(); ++index) {
            const auto &field = fields[index];
            const auto &control = controls[index];
            control->setEnabled(connection.connected() && connection.getIdleSetting(field.key).has_value());
            if (const auto value = connection.takeIdleUpdate(field.key)) {
                auto items = control->getItems();
                const auto label = field.delay ? delayLabel(*value) : control->getItem(static_cast<int>(*value));
                if (control->indexOf(label) == ui::DropDownList::NO_ITEM) {
                    items.push_back(label);
                }
                control->setItems(items, label);
            }
        }
        if (connection.connected()) {
            pollTimer = ctx().timers.create(0.25f, [this] { poll(); });
        }
    }
}
