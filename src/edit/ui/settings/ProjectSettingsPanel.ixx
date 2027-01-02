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

export module etabli.edit.ui.settings.project;
import std;
import etabli.ui.tooltip;
import etabli.edit.launch_profiles;
import etabli.edit.launch_profile;
import etabli.edit.cmake_project;
import etabli.edit.ui.settings.panel;
export namespace etabli::edit {
    class ProjectSettingsPanel : public SettingsPanel {
    public:
        ProjectSettingsPanel(
            std::weak_ptr<CMakeProject> project,
            std::shared_ptr<LaunchProfiles> profiles,
            std::function<LaunchProfileOptions()> options,
            ui::TooltipManager &tooltips);

    protected:
        void addCategories() override;

    private:
        std::weak_ptr<CMakeProject> project;
        std::shared_ptr<LaunchProfiles> profiles;
        std::function<LaunchProfileOptions()> options;
        ui::TooltipManager &tooltips;
    };
}
