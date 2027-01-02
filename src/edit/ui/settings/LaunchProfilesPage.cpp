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

module etabli.edit.ui.settings.launch_profiles;

import std;
import etabli.ui.tooltip;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.json;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.window_event;

namespace etabli::edit {
    LaunchProfilesPage::LaunchProfilesPage(
        std::shared_ptr<LaunchProfiles> profiles,
        std::function<LaunchProfileOptions()> options,
        ui::TooltipManager &tooltips)
        : profiles{std::move(profiles)},
          options{std::move(options)},
          tooltips{tooltips} {}

    void LaunchProfilesPage::onAttach() {
        const Theme theme;
        const Widgets widgets{theme};
        const auto header = widgets.addSettingsRow(*this, _T("launch_profiles"));
        remove = widgets.addIconButton(*header, "trash.svg", ui::Alignment::RIGHT);
        const auto duplicate = widgets.addIconButton(*header, "copy.svg", ui::Alignment::RIGHT);
        selector = header->create<ui::DropDownList>(ui::Alignment::FILL);
        tooltips.add(duplicate, _T("launch_profile_duplicate"), false);
        tooltips.add(remove, _T("launch_profile_remove"), false);
        const auto edit = [this, &widgets](const char *label) {
            auto field = widgets.addSettingsRow(*this, _T(label))->create<ui::TextEdit>(ui::Alignment::FILL);
            subscribe(ui::UIEvent::OnLostFocus, field->id, [this](const auto &) { save(); });
            subscribe(ui::UIEvent::OnKeyDown, field->id, [this](const auto &event) {
                if (event.payload.key == KeyCode::enter || event.payload.key == KeyCode::keypadEnter) {
                    save();
                }
            });
            return field;
        };
        const auto select = [this, &widgets](const char *label) {
            auto field = widgets.addSettingsRow(*this, _T(label))->create<ui::DropDownList>(ui::Alignment::FILL);
            subscribe(ui::UIEvent::OnSelectItem, field->id, [this](const auto &) { save(); });
            return field;
        };
        const auto kind = options().kind;
        name = edit("launch_profile_name");
        if (kind == LaunchProjectKind::FLUTTER) {
            entryPoint = edit("launch_entry_point");
            devices = select("launch_device");
        } else {
            targets = select("launch_target");
        }
        directory = edit("launch_directory");
        arguments = edit(kind == LaunchProjectKind::FLUTTER ? "launch_flutter_arguments" : "launch_arguments");
        environment = edit("launch_environment");
        if (kind != LaunchProjectKind::FLUTTER) {
            behavior = select(kind == LaunchProjectKind::CMAKE ? "launch_build_first" : "launch_reload");
        }
        status = create<ui::Text>(ui::Alignment::TOP, "");
        subscribe(ui::UIEvent::OnSelectItem, selector->id, [this](const auto &event) {
            if (event.payload.index >= 0 && selector->getSelectedIndex() == event.payload.index) {
                profiles->selectIndex(static_cast<std::size_t>(event.payload.index));
                load();
            }
        });
        subscribe(ui::UIEvent::OnClick, duplicate->id, [this](const auto &) {
            if (const auto profile = profiles->getSelected()) {
                profiles->duplicate(*profile);
            } else {
                auto defaults = options().defaults;
                defaults.directory.clear();
                profiles->duplicate(defaults);
            }
            load();
        });
        subscribe(ui::UIEvent::OnClick, remove->id, [this](const auto &) {
            profiles->removeSelected();
            load();
        });
        subscribe(LAUNCH_CHOICES_CHANGED, profiles->getEventId(), [this](const auto &) {
            const auto available = options();
            const auto profile = profiles->getSelected();
            updateChoices(available, profile ? *profile : available.defaults);
        });
        load();
    }

    void LaunchProfilesPage::load() {
        const auto available = options();
        const auto saved = profiles->getSelected();
        const auto &profile = saved ? *saved : available.defaults;
        const auto editable = saved != nullptr;
        selector->setItems(profiles->getLabels(), profiles->getSelectedLabel());
        remove->setEnabled(editable);
        name->setText(editable ? profile.name : _T("launch_profile_default"));
        const auto path = profile.directory.generic_u8string();
        directory->setText(std::string{path.begin(), path.end()});
        std::ostringstream argumentText;
        for (const auto &argument : profile.arguments) {
            if (argumentText.tellp() > 0) {
                argumentText << ' ';
            }
            if (argument.empty() || argument.find_first_of(" \t\"") != std::string::npos) {
                argumentText << std::quoted(argument);
            } else {
                argumentText << argument;
            }
        }
        arguments->setText(argumentText.str());
        auto variables = JsonDocument::parse("{}");
        for (const auto &[key, value] : profile.environment) {
            variables.getRoot().set(key, value);
        }
        environment->setText(variables.dump(-1));
        for (const auto &field : {name, directory, arguments, environment}) {
            field->setEnabled(editable);
        }

        updateChoices(available, profile);
        if (entryPoint) {
            entryPoint->setText(profile.target);
            entryPoint->setEnabled(editable);
        }
        if (behavior) {
            const auto enabled = available.kind == LaunchProjectKind::CMAKE ? profile.buildBeforeLaunch
                                                                            : profile.reloadOnChange;
            behavior->setItems({_T("launch_no"), _T("launch_yes")}, _T(enabled ? "launch_yes" : "launch_no"));
            behavior->setEnabled(editable);
        }
        status->setText("");
    }

    void LaunchProfilesPage::updateChoices(
        const LaunchProfileOptions &available,
        const LaunchProfile &profile) {
        const auto editable = !profile.id.empty();
        if (targets) {
            auto choices = available.targets;
            if (!profile.target.empty() && !std::ranges::contains(choices, profile.target)) {
                choices.push_back(profile.target);
            }
            targets->setItems(choices, profile.target);
            targets->setEnabled(editable && !choices.empty());
        }
        if (devices) {
            auto labels = std::vector<std::string>{_T("launch_current_device")};
            deviceIds = {""};
            auto selected = labels.front();
            for (const auto &[id, label] : available.devices) {
                labels.push_back(label + " (" + id + ")");
                deviceIds.push_back(id);
                if (id == profile.device) {
                    selected = labels.back();
                }
            }
            if (!std::ranges::contains(deviceIds, profile.device)) {
                deviceIds.push_back(profile.device);
                labels.push_back(profile.device);
                selected = labels.back();
            }
            devices->setItems(labels, selected);
            devices->setEnabled(editable);
        }
    }

    void LaunchProfilesPage::save() {
        const auto saved = profiles->getSelected();
        if (!saved) {
            return;
        }
        auto profile = *saved;
        profile.name = name->getText();
        if (profile.name.find_first_not_of(" \t") == std::string::npos ||
            profile.name == _T("launch_profile_default") ||
            std::ranges::any_of(profiles->getList().profiles, [&profile](const auto &other) {
                return other.id != profile.id && other.name == profile.name;
            })) {
            status->setText(_T("launch_profile_name_invalid"));
            return;
        }
        const auto argumentText = arguments->getText();
        profile.arguments.clear();
        std::string argument;
        bool quoted = false;
        bool started = false;
        for (std::size_t i = 0; i < argumentText.size(); ++i) {
            const auto character = argumentText[i];
            if (character == '\0') {
                status->setText(_T("launch_arguments_invalid"));
                return;
            }
            if (!quoted && (character == ' ' || character == '\t')) {
                if (started) {
                    profile.arguments.push_back(std::move(argument));
                    argument.clear();
                    started = false;
                }
                continue;
            }
            started = true;
            if (character == '"') {
                quoted = !quoted;
            } else if (
                quoted && character == '\\' && i + 1 < argumentText.size() &&
                (argumentText[i + 1] == '"' || argumentText[i + 1] == '\\')) {
                argument += argumentText[++i];
            } else {
                argument += character;
            }
        }
        if (quoted) {
            status->setText(_T("launch_arguments_invalid"));
            return;
        }
        if (started) {
            profile.arguments.push_back(std::move(argument));
        }

        const auto vars = JsonDocument::tryParse(environment->getText());
        if (!vars || !vars->getRoot().isObject()) {
            status->setText(_T("launch_profile_values_invalid"));
            return;
        }
        profile.environment.clear();
        const auto variables = vars->getRoot();
        for (const auto &key : variables.getKeys()) {
            const auto value = variables[key];
            const auto text = value.getString();
            if (key.empty() || !(std::isalpha(static_cast<unsigned char>(key.front())) || key.front() == '_') ||
                key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") !=
                    std::string::npos ||
                !value.isString() || text.find('\0') != std::string::npos) {
                status->setText(_T("launch_profile_values_invalid"));
                return;
            }
            profile.environment.emplace(key, text);
        }
        const auto available = options();
        const auto path = directory->getText();
        profile.directory = std::filesystem::path{std::u8string{path.begin(), path.end()}};
        if (profile.directory.is_absolute()) {
            const auto relative = profile.directory.lexically_relative(available.defaults.directory);
            if (!relative.empty() && *relative.begin() != "..") {
                profile.directory = relative == "." ? std::filesystem::path{} : relative;
            }
        }
        if (targets && targets->getSelectedIndex() >= 0) {
            profile.target = targets->getSelectedItem();
        }
        if (devices) {
            const auto index = static_cast<std::size_t>(devices->getSelectedIndex());
            profile.device = index < deviceIds.size() ? deviceIds[index] : std::string{};
            profile.target = entryPoint->getText();
        }
        if (behavior) {
            if (available.kind == LaunchProjectKind::CMAKE) {
                profile.buildBeforeLaunch = behavior->getSelectedIndex() == 1;
            } else {
                profile.reloadOnChange = behavior->getSelectedIndex() == 1;
            }
        }
        profiles->update(std::move(profile));
        selector->setItems(profiles->getLabels(), profiles->getSelectedLabel());
        status->setText("");
    }
}
