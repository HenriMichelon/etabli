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

module etabli.edit.launch_profiles;

import std;
import etabli.context;
import etabli.edit.launch_profile;
import etabli.event_manager;
import etabli.locale;

namespace etabli::edit {
    LaunchProfiles::LaunchProfiles(
        LaunchProfileList profiles,
        std::function<void(const LaunchProfileList &)> save)
        : list{std::move(profiles)},
          save{std::move(save)} {}

    const LaunchProfile *LaunchProfiles::getSelected() const {
        const auto selected = std::ranges::find(list.profiles, list.selected, &LaunchProfile::id);
        return selected == list.profiles.end() ? nullptr : &*selected;
    }

    std::vector<std::string> LaunchProfiles::getLabels() const {
        auto labels = std::vector<std::string>{_T("launch_profile_default")};
        for (const auto &profile : list.profiles) {
            labels.push_back(profile.name);
        }
        return labels;
    }

    std::string LaunchProfiles::getSelectedLabel() const {
        const auto profile = getSelected();
        return profile ? profile->name : _T("launch_profile_default");
    }

    void LaunchProfiles::selectIndex(const std::size_t index) {
        if (index == 0) {
            select({});
        } else if (index <= list.profiles.size()) {
            select(list.profiles[index - 1].id);
        }
    }

    void LaunchProfiles::select(const std::string &id) {
        if (id != list.selected && (id.empty() || std::ranges::contains(list.profiles, id, &LaunchProfile::id))) {
            list.selected = id;
            changed();
        }
    }

    void LaunchProfiles::duplicate(const LaunchProfile &profile) {
        auto copy = profile;
        auto number = std::size_t{1};
        do {
            copy.id = std::to_string(number);
            copy.name = std::vformat(_T("launch_profile_number"), std::make_format_args(number));
            ++number;
        } while (std::ranges::contains(list.profiles, copy.id, &LaunchProfile::id) ||
                 std::ranges::contains(list.profiles, copy.name, &LaunchProfile::name));
        list.selected = copy.id;
        list.profiles.push_back(std::move(copy));
        changed();
    }

    void LaunchProfiles::update(LaunchProfile profile) {
        const auto entry = std::ranges::find(list.profiles, profile.id, &LaunchProfile::id);
        if (entry != list.profiles.end() && *entry != profile) {
            *entry = std::move(profile);
            changed();
        }
    }

    void LaunchProfiles::removeSelected() {
        if (list.selected.empty()) {
            return;
        }
        std::erase_if(list.profiles, [this](const auto &profile) { return profile.id == list.selected; });
        list.selected.clear();
        changed();
    }

    void LaunchProfiles::notifyChoicesChanged() const { ctx().events.push(LAUNCH_CHOICES_CHANGED, eventTarget.id); }

    LaunchProfile LaunchProfiles::resolve(const LaunchProfile &defaults) const {
        auto result = defaults;
        if (const auto profile = getSelected()) {
            result = *profile;
            result.directory = result.directory.empty() ? defaults.directory : defaults.directory / result.directory;
        }
        auto error = std::error_code{};
        result.directory = std::filesystem::canonical(result.directory, error);
        if (error || !std::filesystem::is_directory(result.directory, error)) {
            throw std::runtime_error(_T("launch_directory_invalid"));
        }
        const auto badArgument = std::ranges::any_of(result.arguments, [](const auto &argument) {
            return argument.find('\0') != std::string::npos;
        });
        const auto badEnvironment = std::ranges::any_of(result.environment, [](const auto &entry) {
            const auto &[key, value] = entry;
            return key.empty() || key.find('=') != std::string::npos || key.find('\0') != std::string::npos ||
                   value.find('\0') != std::string::npos;
        });
        if (badArgument || badEnvironment) {
            throw std::runtime_error(_T("launch_profile_values_invalid"));
        }
        return result;
    }

    void LaunchProfiles::changed() {
        save(list);
        ctx().events.push(LAUNCH_PROFILES_CHANGED, eventTarget.id);
    }
}
