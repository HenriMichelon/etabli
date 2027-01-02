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

export module etabli.edit.projects.golang.output_panel;

import std;
import etabli.edit.events;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.theme;
import etabli.ui.panel;
import etabli.ui.tab_container;
import etabli.ui.tooltip;

export namespace etabli::edit {
    struct GoOutputTab {
        std::string name;
        std::shared_ptr<LogPanel> log;
    };

    class GoOutputPanel : public ui::Panel {
    public:
        GoOutputPanel(
            const Theme &theme,
            ui::TooltipManager &tooltips);

        void onAttach() override;
        void onDetach() override;
        void showCommand(const std::string &name);
        void append(
            const std::string &name,
            const LogMessage &message);

    private:
        const Theme &theme;
        ui::TooltipManager &tooltips;
        std::shared_ptr<ui::TabContainer> tabs;
        std::vector<GoOutputTab> commands;
        std::string selectedCommand;
    };
}
