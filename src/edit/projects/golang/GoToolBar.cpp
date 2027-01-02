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

module etabli.edit.projects.golang.toolbar;

import std;
import etabli.context;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.projects.golang.actions;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.event_handler_manager;
import etabli.event_manager;
import etabli.locale;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.tooltip;
import etabli.window_event;

namespace etabli::edit {
    GoToolBar::GoToolBar(
        Context &context,
        const Theme &theme,
        EventId projectId)
        : context{context},
          theme{theme},
          projectId{projectId} {}

    void GoToolBar::onAttach() {
        Widget::onAttach();
        setDrawBackground(false);
        const Widgets widgets{theme};
        constexpr auto right = ui::Alignment::RIGHTCENTER;
        stopButton = widgets.addIconButton(*this, "square.svg", right);
        debugButton = widgets.addIconButton(*this, "bug.svg", right);
        runButton = widgets.addIconButton(*this, "play.svg", right);
        context.tooltipManager.add(stopButton, _T("toolbar_go_stop"), true);
        context.tooltipManager.add(debugButton, _T("toolbar_go_debug"), true);
        context.tooltipManager.add(runButton, _T("toolbar_go_run"), true);

        selector = widgets.addToolbarSelector(*this, right);
        selector->setPlaceHolder(_T("toolbar_go_no_commands"));
        selector->setEnabled(false);
        updateButtons();

        const auto run = [this](const auto &) {
            if (runButton->isEnabled()) {
                if (const auto *command = selectedCommand()) {
                    ctx().events.push(GO_RUN, command->name, projectId);
                } else if (canRunFile) {
                    ctx().events.push(GO_RUN, std::string{}, projectId);
                }
            }
        };
        subscribe(ui::UIEvent::OnClick, runButton->id, run);
        subscribe(RUN_PROJECT, id, run);
        const auto debug = [this](const auto &) {
            if (const auto *command = selectedCommand(); debugButton->isEnabled() && command) {
                ctx().events.push(GO_DEBUG, command->name, projectId);
            }
        };
        subscribe(ui::UIEvent::OnClick, debugButton->id, debug);
        subscribe(DEBUG_PROJECT, id, debug);
        subscribe(ui::UIEvent::OnClick, stopButton->id, [this](const auto &) {
            if (stopButton->isEnabled()) {
                ctx().events.push(GO_STOP, stopTarget, projectId);
            }
        });
        subscribe(ui::UIEvent::OnSelectItem, selector->id, [this](const auto &event) {
            if (event.payload.index == selector->getSelectedIndex()) {
                if (const auto *command = selectedCommand()) {
                    ctx().events.push(GO_SELECT_COMMAND, command->name, projectId);
                }
                updateButtons();
            }
        });
        subscribe(GO_STATE_CHANGED, projectId, [this](const auto &event) {
            const auto &[state, name, loading, failed, ready, target, locked, fileReady] = event.payload;
            stopTarget = target;
            canLaunch = ready;
            canRunFile = fileReady;
            selector->setPlaceHolder(
                locked && !name.empty() ? name
                                        : _T(loading  ? "toolbar_go_discovering"
                                             : failed ? "toolbar_go_discovery_failed"
                                                      : "toolbar_go_no_commands"));
            if (selector->getSelectedItem() != name ||
                !std::ranges::equal(commands, state, {}, &GoCommandState::name, &GoCommandState::name)) {
                std::vector<std::string> names;
                for (const auto &command : state) {
                    names.push_back(command.name);
                }
                selector->setItems(names, name);
            }
            selector->setEnabled(!locked && !state.empty());
            commands = state;
            updateButtons();
        });
        subscribe(WindowEvent::RESIZED, [this, id = context.window.id](const auto &event) {
            if (event.windowId == id) {
                resizeControls();
            }
        });
        resizeControls();
        ctx().events.push(GO_REQUEST_STATE, projectId);
    }

    void GoToolBar::onDetach() {
        Widget::onDetach();
        selector.reset();
        runButton.reset();
        debugButton.reset();
        stopButton.reset();
        commands.clear();
        canRunFile = false;
    }

    void GoToolBar::resizeControls() {
        const auto aspect = getAspectRatio();
        const auto height = Theme::MAIN_TOOLBAR_ICON_SIZE;
        const auto width = height / aspect;
        const auto selectorWidth = Theme::TOOLBAR_SELECTOR_WIDTH / aspect;
        setSize(selectorWidth + 3.0f * width, height);
        selector->setSize(selectorWidth, height);
        runButton->setSize(width, height);
        debugButton->setSize(width, height);
        stopButton->setSize(width, height);
    }

    void GoToolBar::updateButtons() const {
        runButton->setEnabled(canLaunch || canRunFile);
        debugButton->setEnabled(canLaunch);
        const auto command = std::ranges::find(commands, stopTarget, &GoCommandState::name);
        stopButton->setEnabled(
            command != commands.end() && (command->reloadEnabled || (command->running && !command->stopping)));
    }

    const GoCommandState *GoToolBar::selectedCommand() const {
        const auto index = selector->getSelectedIndex();
        if (index >= 0 && static_cast<std::size_t>(index) < commands.size()) {
            return &commands[index];
        }
        return nullptr;
    }
}
