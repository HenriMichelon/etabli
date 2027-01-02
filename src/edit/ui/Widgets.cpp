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

module etabli.edit.ui.widgets;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.keymap;
import etabli.edit.sources.editor_font;
import etabli.event_manager;
import etabli.log;
import etabli.native_window;
import etabli.signal_manager;
import etabli.ui.icon;
import etabli.edit.ui.theme;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.tab_container;
import etabli.ui.terminal_panel;
import etabli.ui.tooltip;
import etabli.window_event;
import etabli.ui.text;

import etabli.utils;

namespace etabli::edit {
    std::shared_ptr<ui::TabContainer> Widgets::addPanelTabs(ui::Widget &parent) const {
        const auto tabs = parent.create<ui::TabContainer>(ui::Alignment::FILL);
        tabs->setResources("");
        tabs->setTabBarHeight(theme.BAR_HEIGHT);
        tabs->subscribe(APPEARANCE_CHANGED, [tabs = tabs.get()](const auto &event) {
            tabs->setTabBarHeight(event.payload.BAR_HEIGHT);
        });
        return tabs;
    }

    std::shared_ptr<ui::Widget> Widgets::addPanelToolbar(
        ui::Widget &parent,
        const bool drawBackground) const {
        const auto bar = parent.create<ui::Panel>(ui::Alignment::TOP);
        bar->setSize(VECTOR_2D_SCREEN_SIZE, theme.BAR_HEIGHT);
        bar->setDrawBackground(drawBackground);
        bar->setPadding(theme.COMPACT_PADDING);
        bar->subscribe(APPEARANCE_CHANGED, [bar = bar.get()](const auto &event) {
            bar->setSize(VECTOR_2D_SCREEN_SIZE, event.payload.BAR_HEIGHT);
            bar->setPadding(event.payload.COMPACT_PADDING);
        });
        return bar;
    }

    std::shared_ptr<ui::IconSVG> Widgets::createIcon(const std::string &iconName) const {
        const auto icon = std::make_shared<ui::IconSVG>();
        icon->setSize(ICON_SIZE, ICON_SIZE);
        const auto applyIcon = [widget = icon.get(), iconName](const Theme &appearance) {
            const auto path = Theme::iconPath(iconName).generic_u8string();
            widget->setSVG(std::string{path.begin(), path.end()}, appearance.ICON_STROKE_WIDTH);
            widget->setScale(appearance.ICON_SCALE);
        };
        applyIcon(theme);
        icon->subscribe(APPEARANCE_CHANGED, [applyIcon](const auto &event) { applyIcon(event.payload); });
        return icon;
    }

    std::shared_ptr<ui::IconSVG> Widgets::addIcon(
        ui::Widget &parent,
        const std::string &iconName) const {
        return parent.add(createIcon(iconName), ui::Alignment::FILL);
    }

    std::shared_ptr<ui::Button> Widgets::createIconButton(const std::string &iconName) const {
        const auto button = std::make_shared<ui::Button>();
        button->setSize(ICON_SIZE, ICON_SIZE);
        addIcon(*button, iconName);
        return button;
    }

    std::shared_ptr<ui::DropDownList> Widgets::addToolbarSelector(
        ui::Widget &parent,
        ui::Alignment alignment) const {
        auto selector = parent.create<ui::DropDownList>(alignment);
        selector->setSize(Theme::TOOLBAR_SELECTOR_WIDTH / parent.getAspectRatio(), ICON_SIZE);
        return selector;
    }

    std::shared_ptr<ui::Widget> Widgets::addSettingsRow(
        ui::Widget &parent,
        const std::string &label) const {
        const auto row = parent.create<ui::Widget>(ui::Alignment::TOP);
        row->setSize(VECTOR_2D_SCREEN_SIZE, Theme::SETTINGS_FIELD_HEIGHT);
        const auto text = row->create<ui::Text>(ui::Alignment::LEFT, label);
        text->setSize(Theme::SETTINGS_LABEL_WIDTH, Theme::SETTINGS_FIELD_HEIGHT);
        return row;
    }

    std::shared_ptr<ui::Button> Widgets::addIconButton(
        ui::Widget &parent,
        const std::string &iconName,
        const ui::Alignment alignment) const {
        const auto button = parent.create<ui::Button>(alignment);
        button->setSize(ICON_SIZE, ICON_SIZE);
        addIcon(*button, iconName);
        return button;
    }
    std::shared_ptr<ui::TerminalPanel> Widgets::createTerminalPanel(
        ui::TooltipManager &tooltips,
        const bool externalSession) const {
        const auto terminalStyle = [](const Theme &appearance) {
            return ui::TerminalStyle{
                .font = loadEditorFont(),
                .fontScale = appearance.TERMINAL_FONT_SCALE,
                .tabPadding = appearance.COMPACT_PADDING,
                .background = appearance.TERMINAL_BACKGROUND_COLOR,
                .foreground = appearance.TERMINAL_FOREGROUND_COLOR,
                .cursor = appearance.TERMINAL_CURSOR_COLOR,
                .selection = appearance.TERMINAL_SELECTION_COLOR,
            };
        };
        auto panel = std::make_shared<ui::TerminalPanel>(
            terminalStyle(theme),
            tooltips,
            ui::TerminalPanelOptions{
                .createToolbar = [widgets = *this](ui::Widget &parent) { return widgets.addPanelToolbar(parent); },
                .createIconButton =
                    [widgets = *this](const std::string &name) { return widgets.createIconButton(name); },
                .getWorkingDirectory =
                    [](const ui::Widget &terminal) {
                        std::filesystem::path directory;
                        ctx().signals.fire(QUERY_PROJECT_DIRECTORY, {terminal.getNativeWindow().id, directory});
                        return directory;
                    },
                .tabNavigationStep =
                    [](const Key &input) {
                        switch (Keymap::match(ShortcutContext::TAB_NAVIGATION, input)) {
                        case ShortcutCommand::PREVIOUS_TAB:
                            return -1;
                        case ShortcutCommand::NEXT_TAB:
                            return 1;
                        default:
                            return 0;
                        }
                    },
                .onStartFailed =
                    [](const ui::Widget &terminal, const std::string &message) {
                        ctx().events.pushFrom(terminal.getNativeWindow().id, LOG_MESSAGE, {LogLevel::ERROR, message});
                    },
                .externalSession = externalSession,
            });
        panel->subscribe(APPEARANCE_CHANGED, [terminal = panel.get(), terminalStyle](const auto &event) {
            terminal->setTerminalStyle(terminalStyle(event.payload));
        });
        return panel;
    }

}
