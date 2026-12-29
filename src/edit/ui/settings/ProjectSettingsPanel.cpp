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
