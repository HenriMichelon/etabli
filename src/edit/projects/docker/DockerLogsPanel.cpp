module etabli.edit.projects.docker.logs_panel;

import std;
import etabli.edit.events;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.tab_container;
import etabli.ui.tooltip;

namespace etabli::edit {
    DockerLogsPanel::DockerLogsPanel(
        const Theme &theme,
        ui::TooltipManager &tooltips)
        : theme{theme},
          tooltips{tooltips} {}

    void DockerLogsPanel::onAttach() {
        Panel::onAttach();
        tabs = Widgets{theme}.addPanelTabs(*this);
    }

    void DockerLogsPanel::onDetach() {
        Panel::onDetach();
        removeAll();
        panels.clear();
        tabs.reset();
    }

    void DockerLogsPanel::setServices(const std::vector<std::string> &services) {
        const auto selected = tabs->getSelectedContent();
        std::string selectedService;
        for (const auto &[service, panel] : panels) {
            if (panel == selected) {
                selectedService = service;
                break;
            }
        }
        tabs->removeAllTabs();
        panels.clear();
        for (const auto &service : services) {
            auto panel = tabs->createTab<LogPanel>(service, theme, tooltips, false);
            if (service == selectedService) {
                tabs->select(tabs->getIndexOf(panel));
            }
            panels.emplace(service, std::move(panel));
        }
    }

    void DockerLogsPanel::append(
        const std::string &service,
        const LogMessage &message) {
        if (const auto panel = panels.find(service); panel != panels.end()) {
            panel->second->append(message);
        }
    }
}
