export module etabli.edit.ui.settings.project;
import std;
import etabli.edit.cmake_project;
import etabli.edit.ui.settings.panel;
export namespace etabli::edit {
    class ProjectSettingsPanel : public SettingsPanel {
    public:
        ProjectSettingsPanel(std::weak_ptr<CMakeProject> project = {});

    protected:
        void addCategories() override;

    private:
        std::weak_ptr<CMakeProject> project;
    };
}
