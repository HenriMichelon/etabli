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
