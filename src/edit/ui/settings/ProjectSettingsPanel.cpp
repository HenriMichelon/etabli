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

module etabli.edit.ui.settings.project;
import std;
import etabli.ui.tooltip;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
import etabli.edit.ui.settings.launch_profiles;
import etabli.edit.cmake_project;
import etabli.edit.project_preferences;
import etabli.edit.ui.settings.toolchains;
import etabli.locale;
import etabli.edit.ui.settings.panel;
namespace etabli::edit {
    ProjectSettingsPanel::ProjectSettingsPanel(
        std::weak_ptr<CMakeProject> project,
        std::shared_ptr<LaunchProfiles> profiles,
        std::function<LaunchProfileOptions()> options,
        ui::TooltipManager &tooltips)
        : SettingsPanel{_T("settings_project_title")},
          project{std::move(project)},
          profiles{std::move(profiles)},
          options{std::move(options)},
          tooltips{tooltips} {}

    void ProjectSettingsPanel::addCategories() {
        if (profiles && options) {
            addCategory(_T("launch_profiles"), std::make_shared<LaunchProfilesPage>(profiles, options, tooltips));
        }
        if (const auto cmake = project.lock()) {
            addCategory(
                _T("settings_toolchains"),
                std::make_shared<ToolchainsSettingsPage>(
                    cmake->getToolchain(),
                    [project = project](const CMakeToolchain &toolchain) {
                        const auto selected = project.lock();
                        return selected && selected->applyToolchain(toolchain);
                    }));
        }
    }
}
