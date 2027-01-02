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

module etabli.edit.projects.flutter.toolbar;

import std;
import etabli.context;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.projects.flutter.actions;
import etabli.edit.projects.flutter.helper;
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
    FlutterToolBar::FlutterToolBar(
        Context &context,
        const Theme &theme,
        EventId projectId)
        : context{context},
          theme{theme},
          projectId{projectId} {}

    void FlutterToolBar::onAttach() {
        Widget::onAttach();
        setDrawBackground(false);
        const Widgets widgets{theme};
        constexpr auto right = ui::Alignment::RIGHTCENTER;
        const auto button = [&](const char *icon, const char *label, FlutterOperation operation) {
            const auto control = widgets.addIconButton(*this, icon, right);
            control->setEnabled(false);
            context.tooltipManager.add(control, _T(label), true);
            const auto execute = [this, control, operation](const auto &) {
                if (control->isEnabled()) {
                    send(operation);
                }
            };
            subscribe(ui::UIEvent::OnClick, control->id, execute);
            if (operation == FlutterOperation::RUN) {
                subscribe(RUN_PROJECT, id, execute);
            } else if (operation == FlutterOperation::DEBUG) {
                subscribe(DEBUG_PROJECT, id, execute);
            } else if (operation == FlutterOperation::BUILD) {
                subscribe(BUILD_PROJECT, id, execute);
            }
            return control;
        };
        hotRestartButton = button("bolt.svg", "toolbar_flutter_hot_restart", FlutterOperation::HOT_RESTART);
        restartButton = button("refresh.svg", "toolbar_flutter_restart", FlutterOperation::RESTART);
        stopButton = button("square.svg", "toolbar_flutter_stop", FlutterOperation::STOP);
        debugButton = button("bug.svg", "toolbar_flutter_debug", FlutterOperation::DEBUG);
        runButton = button("play.svg", "toolbar_flutter_run", FlutterOperation::RUN);
        buildButton = button("hammer.svg", "toolbar_flutter_build", FlutterOperation::BUILD);
        refreshButton = button("undo.svg", "toolbar_flutter_refresh", FlutterOperation::REFRESH);
        selector = widgets.addToolbarSelector(*this, right);
        selector->setPlaceHolder(_T("toolbar_flutter_discovering"));
        selector->setEnabled(false);

        subscribe(ui::UIEvent::OnSelectItem, selector->id, [this](const auto &event) {
            if (event.payload.index == selector->getSelectedIndex()) {
                send(FlutterOperation::SELECT);
            }
        });
        subscribe(FLUTTER_STATE_CHANGED, projectId, [this](const auto &event) { update(event.payload); });
        subscribe(WindowEvent::RESIZED, [this, id = context.window.id](const auto &event) {
            if (event.windowId == id) {
                resizeControls();
            }
        });
        resizeControls();
        ctx().events.push(FLUTTER_REQUEST_STATE, projectId);
    }

    void FlutterToolBar::onDetach() {
        Widget::onDetach();
        selector.reset();
        refreshButton.reset();
        runButton.reset();
        debugButton.reset();
        buildButton.reset();
        stopButton.reset();
        restartButton.reset();
        hotRestartButton.reset();
        state = {};
    }

    void FlutterToolBar::resizeControls() {
        const auto aspect = getAspectRatio();
        const auto height = Theme::MAIN_TOOLBAR_ICON_SIZE;
        const auto width = height / aspect;
        const auto selectorWidth = Theme::TOOLBAR_SELECTOR_WIDTH / aspect;
        const std::array
            buttons{refreshButton, buildButton, runButton, debugButton, stopButton, restartButton, hotRestartButton};
        setSize(selectorWidth + width * buttons.size(), height);
        selector->setSize(selectorWidth, height);
        for (const auto &button : buttons) {
            button->setSize(width, height);
        }
    }

    void FlutterToolBar::update(FlutterState next) {
        if (state.devices != next.devices || state.selectedDevice != next.selectedDevice) {
            std::vector<std::string> labels;
            std::string selection;
            for (const auto &device : next.devices) {
                auto label = std::format("{} ({})", device.name, device.id);
                if (device.id == next.selectedDevice) {
                    selection = label;
                }
                labels.push_back(std::move(label));
            }
            selector->setItems(labels, selection);
        }
        state = std::move(next);
        selector->setPlaceHolder(
            state.deviceLocked ? state.selectedDevice
                               : _T(state.discovering ? "toolbar_flutter_discovering" : "toolbar_flutter_no_devices"));
        const auto idle = !state.discovering && !state.running && !state.building && !state.debugging;
        const auto index = selector->getSelectedIndex();
        buildButton->setEnabled(
            idle && index >= 0 && static_cast<std::size_t>(index) < state.devices.size() &&
            !FlutterHelper::buildTarget(state.devices[index].platform).empty());
        selector->setEnabled(idle && !state.deviceLocked && !state.devices.empty());
        refreshButton->setEnabled(idle);
        runButton->setEnabled(idle && state.canLaunch);
        debugButton->setEnabled(idle && state.canLaunch);
        stopButton->setEnabled(state.running);
        restartButton->setEnabled(state.running && !state.stopping);
        hotRestartButton->setEnabled(state.canHotRestart);
    }

    void FlutterToolBar::send(FlutterOperation operation) const {
        const auto index = selector->getSelectedIndex();
        const auto device = index >= 0 && static_cast<std::size_t>(index) < state.devices.size()
                                ? state.devices[index].id
                                : std::string{};
        ctx().events.push(FLUTTER_COMMAND, {operation, device}, projectId);
    }
}
