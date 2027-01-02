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

module etabli.edit.ui.panel.bottom;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.panel.terminal;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.ui.icon;
import etabli.ui.tab_bar;
import etabli.ui.tab_container;
import etabli.ui.text;
import etabli.ui.tooltip;
import etabli.window_event;

import etabli.utils;

namespace etabli::edit {
    BottomPanel::BottomPanel(
        const Rect &rect,
        const Theme &theme,
        ui::TooltipManager &tooltips)
        : DockedPanel{
              rect,
              theme,
              {},
              RESIZEABLE_TOP},
          tooltips{tooltips},
          expandedHeight{rect.height} {
        setMinimumSize(getMinimumWidth(), MIN_EXPANDED_HEIGHT);
    }

    void BottomPanel::onAttach() {
        DockedPanel::onAttach();
        tabs = std::make_shared<ui::TabContainer>();
        setContent(tabs);
        tabs->setResources("");
        tabs->setTabBarHeight(theme.BAR_HEIGHT);
        tabs->subscribe(APPEARANCE_CHANGED, [tabs = tabs.get()](const auto &event) {
            tabs->setTabBarHeight(event.payload.BAR_HEIGHT);
        });

        const Widgets widgets{theme};
        const auto tabBar = tabs->getTabBar();
        const auto toggle = tabBar->create<ui::Button>(ui::Alignment::RIGHTCENTER);
        toggle->setSize(Widgets::ICON_SIZE, Widgets::ICON_SIZE);
        toggleIcon = toggle->create<ui::IconSVG>(ui::Alignment::FILL);
        const auto updateToggleIcon = [this](const Theme &appearance) {
            const auto path = Theme::iconPath(collapsed ? "arrow-up.svg" : "arrow-down.svg").generic_u8string();
            toggleIcon->setSVG(std::string{path.begin(), path.end()}, appearance.ICON_STROKE_WIDTH);
            toggleIcon->setScale(appearance.ICON_SCALE);
        };
        updateToggleIcon(theme);
        toggleIcon->subscribe(APPEARANCE_CHANGED, [updateToggleIcon](const auto &event) {
            updateToggleIcon(event.payload);
        });
        tooltips.add(toggle, [this] { return _T(collapsed ? "bottom_panel_expand" : "bottom_panel_collapse"); });
        const auto windowId = getNativeWindow().id;
        const auto requestToggle = [windowId] { ctx().events.pushFrom(windowId, TOGGLE_BOTTOM_PANEL); };
        subscribe(ui::UIEvent::OnClick, toggle->id, [requestToggle](const auto &) { requestToggle(); });
        subscribe(TOGGLE_BOTTOM_PANEL, [this, windowId](const auto &event) {
            if (event.windowId == windowId) {
                setCollapsed(!collapsed);
            }
        });

        const auto logs = std::make_shared<LogPanel>(theme, tooltips);
        logs->setName("logs");
        const auto logIcon = widgets.createIcon("logs.svg");
        logsMarker = std::make_shared<ui::Text>("•");
        logsMarker->setConsumeMouseEvent(false);
        tabs->addTab(logIcon, logs, "", nullptr, logsMarker);
        logsMarker->setVisible(false);
        tooltips.add(logIcon, _T("log_tab"), false);
        logs->setOnHiddenLine([marker = logsMarker] { marker->setVisible(true); });

        const auto terminal = std::make_shared<TerminalPanel>(theme, tooltips);
        terminal->setName("terminal");
        const auto terminalIcon = widgets.createIcon("terminal.svg");
        terminalMarker = std::make_shared<ui::Text>("•");
        terminalMarker->setConsumeMouseEvent(false);
        tabs->addTab(terminalIcon, terminal, "", nullptr, terminalMarker);
        terminalMarker->setVisible(false);
        tooltips.add(terminalIcon, _T("tab_terminal"), false);
        terminal->setOnHiddenOutput([marker = terminalMarker] { marker->setVisible(true); });
        subscribe(RUN_TERMINAL_COMMAND, [this, terminal, windowId](const auto &event) {
            if (event.windowId == windowId) {
                terminal->addTerminal(event.payload.arguments, event.payload.workingDirectory);
                showProjectTab(terminal);
                terminal->setFocus();
            }
        });

        subscribe(ui::UIEvent::OnSelectItem, tabs->id, [this](const auto &) { clearSelectedMarker(); });

        subscribe(ui::UIEvent::OnMouseDown, tabBar->id, [this, tabBar, requestToggle](const auto &event) {
            const auto &[button, x, y] = event.payload;
            if (collapsed && button == MouseButton::left && tabBar->getTabAt(x, y) != ui::TabBar::NO_TAB) {
                requestToggle();
            }
        });
    }

    void BottomPanel::onDetach() {
        projectTabs.clear();
        tabs.reset();
        toggleIcon.reset();
        logsMarker.reset();
        terminalMarker.reset();
        DockedPanel::onDetach();
    }

    void BottomPanel::addProjectTab(
        const std::shared_ptr<ui::Widget> &content,
        const std::string &icon,
        const std::string &label) {
        const auto tabIcon = Widgets{theme}.createIcon(icon);
        tabs->addTab(tabIcon, content);
        tooltips.add(tabIcon, label, false);
        projectTabs.push_back(content);
    }

    void BottomPanel::removeProjectTab(const std::shared_ptr<ui::Widget> &content) {
        if (const auto entry = std::ranges::find(projectTabs, content); entry != projectTabs.end()) {
            tabs->removeTab(tabs->getIndexOf(content));
            projectTabs.erase(entry);
        }
    }

    void BottomPanel::clearProjectTabs() {
        for (const auto &content : projectTabs | std::views::reverse) {
            tabs->removeTab(tabs->getIndexOf(content));
        }
        projectTabs.clear();
    }

    void BottomPanel::selectProjectTab(const std::shared_ptr<ui::Widget> &content) {
        if (tabs) {
            const auto index = tabs->getIndexOf(content);
            if (index != ui::TabContainer::NO_TAB && tabs->getSelected() != index) {
                tabs->select(index);
            }
        }
    }

    void BottomPanel::showProjectTab(const std::shared_ptr<ui::Widget> &content) {
        if (tabs) {
            const auto index = tabs->getIndexOf(content);
            if (index != ui::TabContainer::NO_TAB) {
                setCollapsed(false);
                tabs->select(index);
            }
        }
    }

    void BottomPanel::clearSelectedMarker() const {
        const auto selected = tabs->getSelectedContent();
        if (!selected || !selected->isVisible()) {
            return;
        }
        if (selected->getName() == "logs") {
            logsMarker->setVisible(false);
        } else if (selected->getName() == "terminal") {
            terminalMarker->setVisible(false);
        }
    }

    void BottomPanel::setCollapsed(const bool collapse) {
        if (collapsed == collapse) {
            return;
        }
        collapsed = collapse;
        const auto pages = tabs->getContentArea();
        if (collapsed) {
            expandedHeight = getHeight();
            for (auto *widget = getFocusedWidget().get(); widget != nullptr; widget = widget->getParent()) {
                if (widget == pages.get()) {
                    clearFocusedWidget();
                    break;
                }
            }
        }

        const auto minimumHeight = collapsed ? theme.BAR_HEIGHT + RESIZE_GRIP_SIZE + 4.0f * theme.COMPACT_PADDING +
                                                   2.0f * getWidget().getVBorder() + 1.0f
                                             : MIN_EXPANDED_HEIGHT;
        setMinimumSize(getMinimumWidth(), minimumHeight);
        setResizeableBorders(collapsed ? RESIZEABLE_NONE : RESIZEABLE_TOP);
        setHeight(collapsed ? minimumHeight : expandedHeight);
        pages->setVisible(!collapsed);
        if (!collapsed) {
            clearSelectedMarker();
        }
        const auto path = Theme::iconPath(collapsed ? "arrow-up.svg" : "arrow-down.svg").generic_u8string();
        toggleIcon->setSVG(std::string{path.begin(), path.end()}, theme.ICON_STROKE_WIDTH);
    }
}
