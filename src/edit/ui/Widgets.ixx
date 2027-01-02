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

export module etabli.edit.ui.widgets;

import std;
import etabli.ui.drop_down_list;
import etabli.edit.ui.theme;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.icon_svg;
import etabli.ui.tab_container;
import etabli.ui.terminal_panel;
import etabli.ui.tooltip;

export namespace etabli::edit {
    class Widgets {
    public:
        static constexpr float ICON_SIZE{22.0f};

        Widgets(const Theme &theme) : theme{theme} {}

        std::shared_ptr<ui::TabContainer> addPanelTabs(ui::Widget &parent) const;
        std::shared_ptr<ui::Widget> addPanelToolbar(
            ui::Widget &parent,
            bool drawBackground = false) const;
        std::shared_ptr<ui::IconSVG> createIcon(const std::string &iconName) const;
        std::shared_ptr<ui::IconSVG> addIcon(
            ui::Widget &parent,
            const std::string &iconName) const;
        std::shared_ptr<ui::Button> createIconButton(const std::string &iconName) const;
        std::shared_ptr<ui::DropDownList> addToolbarSelector(
            ui::Widget &parent,
            ui::Alignment alignment) const;
        std::shared_ptr<ui::Widget> addSettingsRow(
            ui::Widget &parent,
            const std::string &label) const;

        std::shared_ptr<ui::Button> addIconButton(
            ui::Widget &parent,
            const std::string &iconName,
            ui::Alignment alignment) const;

        std::shared_ptr<ui::TerminalPanel> createTerminalPanel(
            ui::TooltipManager &tooltips,
            bool externalSession = false) const;

    private:
        const Theme &theme;
    };
}
