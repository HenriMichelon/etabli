export module etabli.edit.projects.docker.logs_panel;

import std;
import etabli.edit.events;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.theme;
import etabli.ui.panel;
import etabli.ui.tab_container;
import etabli.ui.tooltip;

export namespace etabli::edit {
    class DockerLogsPanel : public ui::Panel {
    public:
        DockerLogsPanel(
            const Theme &theme,
            ui::TooltipManager &tooltips);

        void onAttach() override;
        void onDetach() override;

        void setServices(const std::vector<std::string> &services);
        void append(
            const std::string &service,
            const LogMessage &message);

    private:
        const Theme &theme;
        ui::TooltipManager &tooltips;
        std::shared_ptr<ui::TabContainer> tabs;
        std::map<std::string, std::shared_ptr<LogPanel>> panels;
    };
}
