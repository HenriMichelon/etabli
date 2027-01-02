export module etabli.app.default_applications_window;

import std;
import etabli.app.file_operations;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.ui.drop_down_list;
import etabli.ui.panel;
import etabli.ui.tab_container;
import etabli.ui.table;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.window_event;

export namespace etabli {
    class DefaultApplicationsWindow final : public SettingsWindow {
    public:
        static const WindowStateKey STATE_KEY;

        DefaultApplicationsWindow(
            Rect workspace,
            const theme::Theme &appearance,
            std::optional<WindowState> state);

        void onAttach() override;
        bool onKeyDown(KeyCode key) override;
        WindowState getState() const;

    private:
        std::optional<WindowState> restoredState;
        std::shared_ptr<ui::TabContainer> tabs;
        std::shared_ptr<ui::Table> table;
        std::shared_ptr<ui::TextEdit> filter;
        std::shared_ptr<ui::Text> count;
        std::shared_ptr<ui::DropDownList> association;
        std::vector<std::string> types;
        std::vector<std::string> filteredTypes;
        std::map<std::string, std::string> overrides;
        std::map<std::string, std::string> systemLabels;
        std::vector<InstalledFileApplication> associationChoices;
        std::string selectedType;

        void addRole(
            ui::Panel &panel,
            const std::string &type,
            const char *label,
            const char *description);
        void createAssociations(ui::Panel &panel);
        void refreshAssociations();
        void selectAssociation(const std::string &type);
        void updateChoices(
            ui::DropDownList &control,
            const std::string &type,
            const std::vector<InstalledFileApplication> &choices);
        void saveChoice(
            const std::string &type,
            const std::vector<InstalledFileApplication> &choices,
            int index);
        std::string systemLabel(const std::string &type);
        std::string applicationLabel(const std::string &type);
    };
}
