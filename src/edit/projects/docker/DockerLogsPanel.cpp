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
