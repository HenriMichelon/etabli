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

export module etabli.edit.ui.panel.bottom;

import std;
import etabli.edit.ui.panel.docked;
import etabli.edit.ui.theme;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.ui.icon_svg;
import etabli.ui.tab_container;
import etabli.ui.text;
import etabli.ui.tooltip;

export namespace etabli::edit {
    class BottomPanel : public DockedPanel {
    public:
        BottomPanel(
            const Rect &rect,
            const Theme &theme,
            ui::TooltipManager &tooltips);

        void onAttach() override;
        void onDetach() override;

        void addProjectTab(
            const std::shared_ptr<ui::Widget> &content,
            const std::string &icon,
            const std::string &label);
        void removeProjectTab(const std::shared_ptr<ui::Widget> &content);
        void clearProjectTabs();
        void selectProjectTab(const std::shared_ptr<ui::Widget> &content);
        void showProjectTab(const std::shared_ptr<ui::Widget> &content);

    private:
        static constexpr float MIN_EXPANDED_HEIGHT{100.0f};

        ui::TooltipManager &tooltips;
        std::shared_ptr<ui::TabContainer> tabs;
        std::shared_ptr<ui::IconSVG> toggleIcon;
        std::shared_ptr<ui::Text> logsMarker;
        std::shared_ptr<ui::Text> terminalMarker;
        std::vector<std::shared_ptr<ui::Widget>> projectTabs;
        float expandedHeight;
        bool collapsed{};

        void setCollapsed(bool collapse);
        void clearSelectedMarker() const;
    };
}
