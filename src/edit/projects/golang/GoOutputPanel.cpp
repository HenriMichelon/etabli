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

module etabli.edit.projects.golang.output_panel;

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
    GoOutputPanel::GoOutputPanel(
        const Theme &theme,
        ui::TooltipManager &tooltips)
        : theme{theme},
          tooltips{tooltips} {}

    void GoOutputPanel::onAttach() {
        Panel::onAttach();
        tabs = Widgets{theme}.addPanelTabs(*this);
        for (const auto &[name, log] : commands) {
            log->setVisible(false);
            tabs->addTab(name, log);
            if (name == selectedCommand) {
                tabs->select(tabs->getIndexOf(log));
            }
        }
    }

    void GoOutputPanel::onDetach() {
        const auto selected = tabs->getSelectedContent();
        for (const auto &command : commands) {
            if (command.log == selected) {
                selectedCommand = command.name;
                break;
            }
        }
        Panel::onDetach();
        tabs.reset();
    }

    void GoOutputPanel::showCommand(const std::string &name) {
        auto command = std::ranges::find(commands, name, &GoOutputTab::name);
        if (command == commands.end()) {
            auto log = std::make_shared<LogPanel>(theme, tooltips, false);
            if (tabs) {
                tabs->addTab(name, log);
            }
            commands.push_back({name, std::move(log)});
            command = std::prev(commands.end());
        }
        selectedCommand = name;
        if (tabs) {
            tabs->select(tabs->getIndexOf(command->log));
        }
    }

    void GoOutputPanel::append(
        const std::string &name,
        const LogMessage &message) {
        if (const auto command = std::ranges::find(commands, name, &GoOutputTab::name); command != commands.end()) {
            command->log->append(message);
        }
    }
}
