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

module etabli.app.display_settings_window;

import std;
import etabli.app.events;
import etabli.app.settings_window;
import etabli.ui.form_window;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.json;
import etabli.locale;
import etabli.platform.wayland.display_settings;
import etabli.timer;
import etabli.timers;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.confirm_dialog;
import etabli.ui.core;
import etabli.ui.dialog_box;
import etabli.ui.display_layout;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.modal_dialog;
import etabli.ui.number_edit;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;

namespace etabli {
    namespace {
        theme::Size logicalSize(const DisplaySettingsOutput &output) {
            const bool rotated = output.transform & 1;
            const auto &mode = output.mode.width > 0 || output.modes.empty() ? output.mode : output.modes.front();
            return {
                std::max(1.0f, (rotated ? mode.height : mode.width) / output.scale),
                std::max(1.0f, (rotated ? mode.width : mode.height) / output.scale)};
        }

        std::string outputLabel(const DisplaySettingsOutput &output) {
            return output.description.empty() ? output.name : std::format("{} · {}", output.name, output.description);
        }

        std::optional<float> displayScale(const std::string &text) {
            const auto value = ui::NumberEdit::parseNumber(text);
            if (!value || !std::isfinite(*value) || *value < 0.25 || *value > 8) {
                return {};
            }
            return static_cast<float>(*value);
        }

        std::string modeLabel(const DisplaySettingsMode &mode) {
            return std::format("{} × {} · {:.3f} Hz", mode.width, mode.height, mode.refresh / 1000.0);
        }

        constexpr std::array transforms{
            "etabli_display_normal",
            "etabli_display_rotate_90",
            "etabli_display_rotate_180",
            "etabli_display_rotate_270",
            "etabli_display_reflect_horizontal",
            "etabli_display_reflect_90",
            "etabli_display_reflect_vertical",
            "etabli_display_reflect_270",
        };
    }

    DisplaySettingsWindow::DisplaySettingsWindow(
        Rect workspace,
        Rect rect,
        std::string savedSelection,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_display_settings"),
              workspace,
              rect,
              appearance.getDisplaySettingsMinimumHeight(),
              appearance} {
        setMinimumSize(
            std::clamp(appearance.getDisplaySettingsMinimumWidth(), 0.0f, workspace.width),
            std::clamp(appearance.getDisplaySettingsMinimumHeight(), 0.0f, workspace.height));
        if (const auto saved = JsonDocument::tryParse(savedSelection)) {
            const auto selection = saved->getRoot();
            selectedOutput = selection.getString("output", "");
            selectedProfile = selection.getString("profile", "");
        }
    }

    std::string DisplaySettingsWindow::getSelection() const {
        JsonDocument document;
        const auto selection = document.getRoot();
        selection.set("output", selectedOutput);
        selection.set("profile", selectedProfile);
        return document.dump(-1);
    }

    DisplaySettingsWindow::~DisplaySettingsWindow() {
        if (pollTimer) {
            pollTimer->stop();
        }
    }

    void DisplaySettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        auto &content = getForm();
        const auto layoutResource = std::format("height={}", appearance.getDisplayLayoutHeight());
        const auto row = [this] { return createFormRow(appearance.getSettingsFieldHeight()); };
        const auto field = [this](const char *label) {
            return createLabeledFormRow(
                appearance.getSettingsFieldHeight(),
                appearance.getDisplaySettingsLabelWidth(),
                _T(label));
        };
        const auto button =
            [this](ui::Panel &panel, const char *label, std::function<void()> action, ui::Alignment alignment) {
                return createFormButton(
                           panel,
                           appearance.getDisplaySettingsButtonWidth(),
                           _T(label),
                           std::move(action),
                           alignment)
                    .button;
            };

        layout = content.create<ui::DisplayLayout>(
            layoutResource,
            ui::Alignment::TOP,
            appearance.getDirectoryButtonResource(),
            appearance.getDirectorySelectionResource());
        outputField = field("etabli_display_output")->create<ui::DropDownList>(ui::Alignment::FILL);
        modeField = field("etabli_display_mode")->create<ui::DropDownList>(ui::Alignment::FILL);
        transformField = field("etabli_display_transform")->create<ui::DropDownList>(ui::Alignment::FILL);
        scaleField = field("etabli_display_scale")->create<ui::NumberEdit>(ui::Alignment::FILL);

        const auto flags = row();
        const auto check = [&](const char *label) {
            auto widget = flags->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
            flags->create<ui::Text>(ui::Alignment::LEFTCENTER, _T(label));
            return widget;
        };
        enabledField = check("etabli_display_enabled");
        primaryField = check("etabli_display_primary");
        adaptiveField = check("etabli_display_adaptive_sync");

        quickLayout = field("etabli_display_quick_layout")
                          ->create<ui::DropDownList>(
                              ui::Alignment::FILL,
                              std::vector<std::string>{
                                  _T("etabli_display_extend"),
                                  _T("etabli_display_mirror"),
                                  _T("etabli_display_first_only"),
                                  _T("etabli_display_second_only")});
        const auto actions = row();
        applyButton = button(*actions, "etabli_display_apply", [this] { apply(); }, ui::Alignment::RIGHT);
        button(
            *actions,
            "etabli_display_identify",
            [this] { request(DisplaySettingsCommand::Identify); },
            ui::Alignment::LEFT);
        profileField = field("etabli_display_profile")->create<ui::DropDownList>(ui::Alignment::FILL);
        const auto profileActions = row();
        button(
            *profileActions,
            "etabli_display_delete",
            [this] { request(DisplaySettingsCommand::Delete, profileField->getSelectedItem()); },
            ui::Alignment::RIGHT);
        button(
            *profileActions,
            "etabli_display_load",
            [this] { request(DisplaySettingsCommand::Load, profileField->getSelectedItem()); },
            ui::Alignment::RIGHT);
        profileName = field("etabli_display_profile_name")->create<ui::TextEdit>(ui::Alignment::FILL);
        const auto nameActions = row();
        button(
            *nameActions,
            "etabli_display_rename",
            [this] {
                request(DisplaySettingsCommand::Rename, profileField->getSelectedItem(), profileName->getText());
            },
            ui::Alignment::RIGHT);
        button(
            *nameActions,
            "etabli_display_save",
            [this] { request(DisplaySettingsCommand::Save, profileName->getText()); },
            ui::Alignment::RIGHT);
        automaticField = field("etabli_display_automatic")->create<ui::DropDownList>(ui::Alignment::FILL);
        const auto promptRow = row();
        promptField = promptRow->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
        promptRow->create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_display_prompt_on_connect"));
        status = row()->create<ui::Text>(ui::Alignment::FILL);

        subscribe(ui::DisplayLayout::OnSelect, layout->id, [this](const auto &event) { selectOutput(event.payload); });
        subscribe(ui::DisplayLayout::OnMove, layout->id, [this](const auto &event) {
            if (event.payload.index < outputs.size()) {
                auto &output = outputs[event.payload.index];
                output.x = static_cast<int>(event.payload.position.x);
                output.y = static_cast<int>(event.payload.position.y);
                dirty = true;
            }
        });
        subscribe(ui::UIEvent::OnSelectItem, outputField->id, [this](const auto &event) {
            selectOutput(static_cast<std::size_t>(event.payload.index));
        });
        subscribe(ui::UIEvent::OnSelectItem, modeField->id, [this](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (selection < outputs.size() && index < availableModes.size()) {
                outputs[selection].mode = availableModes[index];
                dirty = true;
                updateLayout();
            }
        });
        subscribe(ui::UIEvent::OnSelectItem, transformField->id, [this](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (selection < outputs.size() && index < transforms.size()) {
                outputs[selection].transform = static_cast<int>(index);
                dirty = true;
                updateLayout();
            }
        });
        subscribe(ui::UIEvent::OnTextChange, scaleField->id, [this](const auto &) {
            if (selection < outputs.size()) {
                const auto scale = displayScale(scaleField->getText());
                if (scale && outputs[selection].scale != *scale) {
                    outputs[selection].scale = *scale;
                    dirty = true;
                    updateLayout();
                }
            }
        });
        subscribe(ui::UIEvent::OnStateChange, enabledField->id, [this](const auto &) {
            if (selection < outputs.size()) {
                auto &output = outputs[selection];
                const auto enabled = enabledField->getState() == ui::CheckWidget::CHECK;
                if (output.enabled == enabled) {
                    return;
                }
                output.enabled = enabled;
                if (output.enabled && output.mode.width <= 0 && !output.modes.empty()) {
                    output.mode = output.modes.front();
                }
                dirty = true;
                updateLayout();
                updateControls();
            }
        });
        subscribe(ui::UIEvent::OnStateChange, adaptiveField->id, [this](const auto &) {
            if (selection < outputs.size()) {
                const auto enabled = adaptiveField->getState() == ui::CheckWidget::CHECK;
                if (outputs[selection].adaptiveSync != enabled) {
                    outputs[selection].adaptiveSync = enabled;
                    dirty = true;
                }
            }
        });
        subscribe(ui::UIEvent::OnStateChange, primaryField->id, [this](const auto &) {
            if (selection < outputs.size()) {
                const auto enabled = primaryField->getState() == ui::CheckWidget::CHECK;
                if (outputs[selection].primary == enabled) {
                    return;
                }
                for (std::size_t i = 0; i < outputs.size(); ++i) {
                    outputs[i].primary = i == selection && enabled;
                }
                dirty = true;
            }
        });
        subscribe(ui::UIEvent::OnSelectItem, quickLayout->id, [this](const auto &event) {
            applyQuickLayout(static_cast<std::size_t>(event.payload.index));
        });
        subscribe(ui::UIEvent::OnSelectItem, profileField->id, [this](const auto &) {
            selectedProfile = profileField->getSelectedItem();
            ctx().events.push(OnSelectionChanged, id);
        });
        subscribe(ui::UIEvent::OnSelectItem, automaticField->id, [this](const auto &event) {
            if (event.payload.index >= 0) {

                std::string choice;
                if (event.payload.index == 1) {
                    choice = "\t";
                } else if (
                    event.payload.index > 1 &&
                    static_cast<std::size_t>(event.payload.index - 2) < profileNames.size()) {
                    choice = profileNames[static_cast<std::size_t>(event.payload.index) - 2];
                }
                request(DisplaySettingsCommand::Automatic, choice);
            }
        });
        subscribe(ui::UIEvent::OnStateChange, promptField->id, [this](const auto &) {
            const bool enabled = promptField->getState() == ui::CheckWidget::CHECK;
            if (enabled != promptOnConnect) {
                request(DisplaySettingsCommand::Prompt, enabled ? "1" : "0");
            }
        });
        updateControls();
        poll();
    }

    void DisplaySettingsWindow::onDetach() {
        closeConfirmation();
        if (pollTimer) {
            pollTimer->stop();
        }
        if (preview || waiting) {
            connection.send(DisplaySettingsCommand::Revert);
            connection.poll(false);
        }
        SettingsWindow::onDetach();
    }

    void DisplaySettingsWindow::showNewDisplay() {
        status->setText(_T("etabli_display_new_output"));
        quickLayout->setFocus();
    }

    void DisplaySettingsWindow::showConfirmation() {
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            _T("etabli_display_settings"),
            getConfirmationMessage(),
            std::vector<std::string>{_T("etabli_display_confirm"), _T("etabli_display_revert")});
        dialog->setOnClose([self = weak_from_this(), source = std::weak_ptr{dialog}](auto button) {
            const auto owner = self.lock();
            const auto active = source.lock();
            if (!owner || !active) {
                return;
            }
            auto &window = static_cast<DisplaySettingsWindow &>(*owner);
            if (window.confirmation != active) {
                return;
            }
            window.closeConfirmation();
            if (window.preview) {
                window.request(
                    button == ui::ConfirmDialog::BUTTON_CONFIRM ? DisplaySettingsCommand::Confirm
                                                                : DisplaySettingsCommand::Revert);
            }
        });
        confirmation = dialog;
        dialog->setCloseButtonVisible(true);
        dialog->add(static_cast<const ui::Window &>(*this));
        dialog->getDialog().setDefaultButton(1);
        dialog->show();
    }

    void DisplaySettingsWindow::closeConfirmation() {
        if (const auto dialog = std::exchange(confirmation, {})) {
            dialog->setOnClose({});
            dialog->close();
        }
    }

    std::string DisplaySettingsWindow::getConfirmationMessage() const {
        const auto remaining = std::chrono::ceil<std::chrono::seconds>(
            previewExpires - std::chrono::steady_clock::now());
        return std::format(
            "{} ({} s)",
            _T("etabli_display_preview_message"),
            std::max<std::chrono::seconds::rep>(0, remaining.count()));
    }

    void DisplaySettingsWindow::poll() {
        connection.poll();
        const auto result = connection.takeResult();
        if (result) {
            waiting = false;
            status->setText("");
            if (!*result) {
                ctx().events.push(
                    SHOW_ERROR_DIALOG,
                    {_T("etabli_display_settings"), _T("etabli_display_error"), weak_from_this()});
            }
            updateControls();
        }
        if (const auto payload = connection.takeState()) {
            receive(*payload);
        }
        if (confirmation) {
            confirmation->setMessage(getConfirmationMessage());
        }
        if (connection.connected()) {
            pollTimer = ctx().timers.create(0.25f, [this] { poll(); });
        } else {
            closeConfirmation();
            preview = false;
            waiting = false;
            if (!result || *result) {
                ctx().events.push(
                    SHOW_ERROR_DIALOG,
                    {_T("etabli_display_settings"), _T("etabli_display_unavailable"), weak_from_this()});
            }
        }
    }

    void DisplaySettingsWindow::receive(const std::string &payload) {
        const auto document = JsonDocument::tryParse(payload);
        if (!document) {
            return;
        }
        const auto root = document->getRoot();
        const auto settings = root["settings"];
        const auto devices = root["devices"];
        if (!settings.isArray() || settings.getSize() != devices.getSize()) {
            return;
        }
        promptOnConnect = root.getBoolean("prompt", false);
        promptField->setState(promptOnConnect ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
        const auto activePreview = root.getBoolean("preview", false);
        const auto currentRevision = connection.getRevision();
        if (!revision || currentRevision != *revision || activePreview != preview) {
            const bool wasPreview = preview;
            preview = activePreview;
            revision = currentRevision;
            outputs.clear();
            std::vector<std::string> names;
            for (std::size_t i = 0; i < devices.getSize(); ++i) {
                const auto device = devices[i];
                const auto item = settings[i].getValues();
                if (item.size() < 11) {
                    return;
                }
                DisplaySettingsOutput output{
                    .name = device.getString("name", ""),
                    .description = device.getString("description", ""),
                    .mode =
                        {static_cast<int>(item[3].getInteger()),
                         static_cast<int>(item[4].getInteger()),
                         static_cast<int>(item[5].getInteger()),
                         item[8].getInteger() != 0},
                    .x = static_cast<int>(item[1].getInteger()),
                    .y = static_cast<int>(item[2].getInteger()),
                    .transform = static_cast<int>(item[6].getInteger()),
                    .scale = std::max(0.25f, item[9].getFloat(1)),
                    .enabled = item[0].getInteger() != 0,
                    .adaptiveSync = item[7].getInteger() != 0,
                    .primary = item[10].getInteger() != 0};
                for (const auto &mode : device["modes"].getValues()) {
                    const auto dimensions = mode.getValues();
                    if (dimensions.size() == 3) {
                        output.modes.push_back(
                            {static_cast<int>(dimensions[0].getInteger()),
                             static_cast<int>(dimensions[1].getInteger()),
                             static_cast<int>(dimensions[2].getInteger()),
                             true});
                    }
                }
                if (output.modes.empty() && output.mode.width > 0) {
                    output.modes.push_back(output.mode);
                }
                names.push_back(outputLabel(output));
                outputs.push_back(std::move(output));
            }
            dirty = false;
            const auto found = std::ranges::find(outputs, selectedOutput, &DisplaySettingsOutput::name);
            selection = found == outputs.end() ? 0 : static_cast<std::size_t>(found - outputs.begin());
            if (!outputs.empty()) {
                selectedOutput = outputs[selection].name;
            }
            outputField->setItems(names, outputs.empty() ? "" : outputLabel(outputs[selection]));
            updateLayout();
            updateControls();
            if (preview && !wasPreview) {
                previewExpires = std::chrono::steady_clock::now() + std::chrono::seconds{15};
                showConfirmation();
            } else if (!preview && wasPreview) {
                closeConfirmation();
            }
        }
        std::vector<std::string> profiles;
        for (const auto &entry : root["profiles"].getValues()) {
            profiles.push_back(entry.getString());
        }
        const auto automatic = root.getString("automatic", "\t");
        if (profiles != profileNames || automatic != automaticProfile || automaticField->getCount() == 0) {
            profileNames = std::move(profiles);
            automaticProfile = automatic;
            profileField->setItems(profileNames, selectedProfile);
            std::vector<std::string> choices{_T("etabli_display_no_automatic"), _T("etabli_display_last_layout")};
            for (const auto &name : profileNames) {
                choices.push_back(std::format("• {}", name));
            }
            automaticField->setItems(
                choices,
                automaticProfile.empty()   ? choices.front()
                : automaticProfile == "\t" ? choices[1]
                                           : std::format("• {}", automaticProfile));
        }
    }

    void DisplaySettingsWindow::selectOutput(std::size_t index) {
        if (index >= outputs.size() || index == selection) {
            return;
        }
        selection = index;
        selectedOutput = outputs[index].name;
        outputField->setItems(outputField->getItems(), outputLabel(outputs[index]));
        layout->select(index);
        updateControls();
        ctx().events.push(OnSelectionChanged, id);
    }

    void DisplaySettingsWindow::updateLayout() {
        std::vector<ui::DisplayLayoutItem> items;
        items.reserve(outputs.size());
        for (std::size_t i = 0; i < outputs.size(); ++i) {
            const auto &output = outputs[i];
            const auto size = logicalSize(output);
            items.push_back(
                {{static_cast<float>(output.x), static_cast<float>(output.y), size.width, size.height},
                 std::format("{} · {}", i + 1, output.name),
                 output.enabled});
        }
        layout->setItems(std::move(items), selection);
    }

    void DisplaySettingsWindow::updateControls() {
        const auto editable = selection < outputs.size() && !preview && !waiting;
        layout->setEnabled(editable);
        outputField->setEnabled(editable);
        applyButton->setEnabled(editable);
        quickLayout->setEnabled(editable && outputs.size() > 1);
        for (const auto &control : std::array<std::shared_ptr<ui::Widget>, 6>{
                 modeField,
                 transformField,
                 scaleField,
                 enabledField,
                 primaryField,
                 adaptiveField}) {
            control->setEnabled(editable);
        }
        if (selection >= outputs.size()) {
            return;
        }
        const auto &output = outputs[selection];
        availableModes = output.modes;
        if (output.mode.width > 0 && std::ranges::find(availableModes, output.mode) == availableModes.end()) {
            availableModes.push_back(output.mode);
        }
        std::vector<std::string> labels;
        for (const auto &mode : availableModes) {
            labels.push_back(modeLabel(mode));
        }
        modeField->setItems(labels, output.mode.width > 0 ? modeLabel(output.mode) : "");
        labels.clear();
        for (const auto *name : transforms) {
            labels.push_back(_T(name));
        }
        const auto transform = static_cast<std::size_t>(output.transform);
        transformField->setItems(labels, transform < labels.size() ? labels[transform] : "");
        scaleField->setValue(output.scale);
        enabledField->setState(output.enabled ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
        adaptiveField->setState(output.adaptiveSync ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
        primaryField->setState(output.primary ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
    }

    void DisplaySettingsWindow::applyQuickLayout(std::size_t index) {
        if (index > 3 || outputs.size() < 2) {
            return;
        }
        if (index == 1) {
            const auto possible = std::ranges::find_if(outputs.front().modes, [this](const auto &candidate) {
                return std::ranges::all_of(outputs, [&](const auto &output) {
                    return std::ranges::any_of(output.modes, [&](const auto &mode) {
                        return mode.width == candidate.width && mode.height == candidate.height;
                    });
                });
            });
            if (possible == outputs.front().modes.end()) {
                ctx().events.push(
                    SHOW_ERROR_DIALOG,
                    {_T("etabli_display_settings"), _T("etabli_display_no_common_mode"), weak_from_this()});
                return;
            }
            const auto width = possible->width;
            const auto height = possible->height;
            for (auto &output : outputs) {
                output.mode = *std::ranges::find_if(output.modes, [&](const auto &mode) {
                    return mode.width == width && mode.height == height;
                });
                output.enabled = true;
                output.x = 0;
                output.y = 0;
                output.scale = 1;
                output.transform = 0;
            }
        } else {
            int x = 0;
            for (std::size_t i = 0; i < outputs.size(); ++i) {
                auto &output = outputs[i];
                output.enabled = index == 0 || i == index - 2;
                if (output.enabled && output.mode.width <= 0 && !output.modes.empty()) {
                    output.mode = output.modes.front();
                }
                output.x = x;
                output.y = 0;
                if (output.enabled) {
                    x += static_cast<int>(std::ceil(logicalSize(output).width));
                }
            }
        }
        dirty = true;
        updateLayout();
        updateControls();
    }

    void DisplaySettingsWindow::request(
        DisplaySettingsCommand command,
        const std::string &value,
        const std::string &other) {
        if (waiting || (dirty && command == DisplaySettingsCommand::Save)) {
            if (dirty && command == DisplaySettingsCommand::Save) {
                ctx().events.push(
                    SHOW_ERROR_DIALOG,
                    {_T("etabli_display_settings"), _T("etabli_display_apply_before_saving"), weak_from_this()});
            }
            return;
        }
        waiting = connection.send(command, value, other);
        if (!waiting) {
            ctx().events.push(
                SHOW_ERROR_DIALOG,
                {_T("etabli_display_settings"), _T("etabli_display_unavailable"), weak_from_this()});
        }
    }

    void DisplaySettingsWindow::apply() {
        if (selection >= outputs.size()) {
            return;
        }
        const auto scale = displayScale(scaleField->getText());
        if (!scale) {
            ctx().events.push(
                SHOW_ERROR_DIALOG,
                {_T("etabli_display_settings"), _T("etabli_display_invalid_scale"), weak_from_this()});
            return;
        }
        outputs[selection].scale = *scale;
        JsonDocument document;
        const auto configuration = document.getRoot().setArray("outputs");
        for (const auto &output : outputs) {
            const auto item = configuration.addArray();
            item.add(static_cast<int>(output.enabled));
            item.add(output.x);
            item.add(output.y);
            item.add(output.mode.width);
            item.add(output.mode.height);
            item.add(output.mode.refresh);
            item.add(output.transform);
            item.add(static_cast<int>(output.adaptiveSync));
            item.add(static_cast<int>(output.mode.advertised));
            item.add(output.scale);
            item.add(static_cast<int>(output.primary && output.enabled));
        }
        request(DisplaySettingsCommand::Preview, document.dump(-1));
    }
}
