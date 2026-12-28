module etabli.edit.ui.settings.project;
import std;
import etabli.edit.cmake_project;
import etabli.edit.project_preferences;
import etabli.edit.ui.settings.toolchains;
import etabli.locale;
import etabli.edit.ui.settings.panel;
namespace etabli::edit {
    ProjectSettingsPanel::ProjectSettingsPanel(std::weak_ptr<CMakeProject> project)
        : SettingsPanel{_T("settings_project_title")},
          project{std::move(project)} {}

    void ProjectSettingsPanel::addCategories() {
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
