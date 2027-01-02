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

module etabli.app.input_settings_window;

import std;
import etabli.app.events;
import etabli.app.settings_window;
import etabli.ui.form_window;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.platform.wayland.input_settings;
import etabli.timer;
import etabli.timers;
import etabli.ui.alignment;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.number_edit;
import etabli.ui.panel;
import etabli.ui.text;

namespace etabli {
    namespace {
        struct InputNumberField {
            InputSetting setting;
            const char *label;
            int minimum;
            int maximum;
        };

        constexpr std::array numberFields{
            InputNumberField{InputSetting::RepeatRate, "etabli_input_repeat_rate", 0, 1000},
            InputNumberField{InputSetting::RepeatDelay, "etabli_input_repeat_delay", 0, 10000},
            InputNumberField{InputSetting::Acceleration, "etabli_input_acceleration", -100, 100},
        };

        struct InputCheckField {
            InputSetting setting;
            const char *label;
        };

        constexpr std::array checkFields{
            InputCheckField{InputSetting::Tap, "etabli_input_tap"},
            InputCheckField{InputSetting::NaturalScroll, "etabli_input_natural_scroll"},
            InputCheckField{InputSetting::TwoFingerScroll, "etabli_input_two_finger_scroll"},
            InputCheckField{InputSetting::DisableWhileTyping, "etabli_input_disable_while_typing"},
        };
    }

    InputSettingsWindow::InputSettingsWindow(
        Rect workspace,
        Rect rect,
        std::string savedSelection,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_input_settings"),
              workspace,
              rect,
              appearance.getInputSettingsMinimumHeight(),
              appearance},
          savedSelection{std::move(savedSelection)} {
        setMinimumSize(
            std::min(workspace.width, appearance.getInputSettingsMinimumWidth()),
            std::min(workspace.height, appearance.getInputSettingsMinimumHeight()));
    }

    void InputSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        auto &content = getForm();
        content.skipInvisibleChildren(true);
        const auto field = [this](const char *label) {
            return createLabeledFormRow(
                appearance.getSettingsFieldHeight(),
                appearance.getInputSettingsLabelWidth(),
                _T(label));
        };
        deviceField = field("etabli_input_device")->create<ui::DropDownList>(ui::Alignment::FILL);
        subscribe(ui::UIEvent::OnSelectItem, deviceField->id, [this](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            const auto &devices = connection.getDevices();
            if (index >= devices.size()) {
                return;
            }
            selectedDevice = devices[index].id;
            savedSelection = devices[index].identity;
            updateControls(true);
            ctx().events.push(OnSelectionChanged, id);
        });

        for (std::size_t i = 0; i < numberFields.size(); ++i) {
            const auto spec = numberFields[i];
            auto &row = rows[static_cast<std::size_t>(spec.setting)];
            row = field(spec.label);
            auto &control = numbers[i];
            control = row->create<ui::NumberEdit>(ui::Alignment::FILL, 0.0, true);
            subscribe(ui::UIEvent::OnNumberChange, control->id, [this, i, spec](const auto &event) {
                const auto value = event.payload.value;
                if (value != numbers[i]->getValue()) {
                    return;
                }
                if (value >= spec.minimum && value <= spec.maximum) {
                    apply(spec.setting, static_cast<int>(value));
                } else {
                    updateControls(true);
                }
            });
        }

        auto &profileRow = rows[static_cast<std::size_t>(InputSetting::AccelerationProfile)];
        profileRow = field("etabli_input_acceleration_profile");
        profileField = profileRow->create<ui::DropDownList>(
            ui::Alignment::FILL,
            std::vector<std::string>{_T("etabli_input_adaptive"), _T("etabli_input_flat")});
        subscribe(ui::UIEvent::OnSelectItem, profileField->id, [this](const auto &event) {
            apply(InputSetting::AccelerationProfile, event.payload.index);
        });

        for (std::size_t i = 0; i < checkFields.size(); ++i) {
            const auto spec = checkFields[i];
            auto &row = rows[static_cast<std::size_t>(spec.setting)];
            row = field(spec.label);
            auto &control = checks[i];
            control = row->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
            subscribe(ui::UIEvent::OnStateChange, control->id, [this, i, spec](const auto &) {
                const auto value = checks[i]->getState() == ui::CheckWidget::CHECK ? 1 : 0;
                const auto displayed = displayedValues[static_cast<std::size_t>(spec.setting)];
                if (displayed && (*displayed == 1) != (value == 1)) {
                    apply(spec.setting, value);
                }
            });
        }

        status = content.create<ui::Text>(ui::Alignment::TOP, "");
        updateControls(true);
        poll();
    }

    void InputSettingsWindow::onDetach() {
        if (pollTimer) {
            pollTimer->stop();
            pollTimer.reset();
        }
        SettingsWindow::onDetach();
    }

    void InputSettingsWindow::poll() {
        connection.poll();
        const auto &devices = connection.getDevices();
        std::vector<std::uint32_t> ids;
        ids.reserve(devices.size());
        for (const auto &device : devices) {
            ids.push_back(device.id);
        }
        const bool changed = ids != deviceIds;
        if (changed) {
            deviceIds = std::move(ids);
            auto selected = std::ranges::find(devices, savedSelection, &InputSettingsDevice::identity);
            if (const auto current = std::ranges::find(devices, selectedDevice, &InputSettingsDevice::id);
                current != devices.end() && (selected == devices.end() || current->identity == savedSelection)) {
                selected = current;
            }
            if (selected == devices.end()) {
                selected = devices.begin();
            }
            selectedDevice = selected != devices.end() ? selected->id : 0;
            if (selectedDevice && savedSelection.empty()) {
                savedSelection = selected->identity;
                ctx().events.push(OnSelectionChanged, id);
            }
            std::vector<std::string> labels;
            for (const auto &device : devices) {
                const auto duplicates = std::ranges::count(devices, device.name, &InputSettingsDevice::name);
                labels.push_back(duplicates > 1 ? std::format("{} ({})", device.name, device.id) : device.name);
            }
            deviceField->setItems(labels, selectedDevice ? labels[selected - devices.begin()] : std::string{});
        }
        deviceField->setEnabled(!devices.empty());
        const bool failure = connection.takeFailure();
        if (failure) {
            ctx().events.push(
                SHOW_ERROR_DIALOG,
                {_T("etabli_input_settings"), _T("etabli_input_failed"), weak_from_this()});
        }
        if (devices.empty()) {
            status->setText(_T(connection.isReady() ? "etabli_input_no_devices" : "etabli_input_unavailable"));
        } else if (changed) {
            status->setText("");
        }
        updateControls(changed || failure);
        pollTimer = ctx().timers.create(0.10f, [this] { poll(); });
    }

    void InputSettingsWindow::updateControls(bool reset) {
        const auto &devices = connection.getDevices();
        const auto selected = std::ranges::find(devices, selectedDevice, &InputSettingsDevice::id);
        const auto values = selected == devices.end() ? InputSettingValues{} : selected->values;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            rows[i]->setVisible(values[i].has_value());
        }
        for (std::size_t i = 0; i < numberFields.size(); ++i) {
            const auto key = static_cast<std::size_t>(numberFields[i].setting);
            if (values[key] && (reset || (!numbers[i]->isFocused() && displayedValues[key] != values[key]))) {
                displayedValues[key] = values[key];
                numbers[i]->setValue(*values[key]);
            }
        }
        const auto profile = static_cast<std::size_t>(InputSetting::AccelerationProfile);
        if (values[profile] && (reset || displayedValues[profile] != values[profile])) {
            profileField->setItems(profileField->getItems(), profileField->getItem(*values[profile]));
            displayedValues[profile] = values[profile];
        }
        for (std::size_t i = 0; i < checkFields.size(); ++i) {
            const auto key = static_cast<std::size_t>(checkFields[i].setting);
            if (values[key] && (reset || displayedValues[key] != values[key])) {
                displayedValues[key] = values[key];
                checks[i]->setState(*values[key] == 1 ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
            }
        }
    }

    void InputSettingsWindow::apply(
        InputSetting setting,
        int value) {
        const auto key = static_cast<std::size_t>(setting);
        const auto &devices = connection.getDevices();
        const auto selected = std::ranges::find(devices, selectedDevice, &InputSettingsDevice::id);
        if (selected != devices.end() && selected->values[key] && displayedValues[key] != value) {
            displayedValues[key] = value;
            status->setText("");
            connection.set(selectedDevice, setting, value);
        }
    }
}
