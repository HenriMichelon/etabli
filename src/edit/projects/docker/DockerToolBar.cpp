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

module etabli.edit.projects.docker.toolbar;

import std;
import etabli.context;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.projects.docker.actions;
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
    DockerToolBar::DockerToolBar(
        Context &context,
        const Theme &theme,
        EventId projectId)
        : context{context},
          theme{theme},
          projectId{projectId} {}

    void DockerToolBar::onAttach() {
        Widget::onAttach();
        setDrawBackground(false);
        const Widgets widgets{theme};
        constexpr auto right = ui::Alignment::RIGHTCENTER;
        const auto button = [&](const char *icon, const char *label, DockerOperation operation) {
            const auto control = widgets.addIconButton(*this, icon, right);
            control->setEnabled(false);
            context.tooltipManager.add(control, _T(label), true);
            const auto execute = [this, control, operation](const auto &) {
                if (!control->isEnabled()) {
                    return;
                }
                const auto index = services->getSelectedIndex();
                if (index >= 0 && static_cast<std::size_t>(index) <= serviceNames.size()) {
                    const auto service = index == 0 ? std::string{} : serviceNames[index - 1];
                    ctx().events.push(DOCKER_COMMAND, {operation, service}, projectId);
                }
            };
            subscribe(ui::UIEvent::OnClick, control->id, execute);
            if (operation == DockerOperation::RUN) {
                subscribe(RUN_PROJECT, id, execute);
            }
            return control;
        };
        buttons = {
            button("refresh.svg", "toolbar_docker_restart", DockerOperation::RESTART),
            button("square.svg", "toolbar_docker_stop", DockerOperation::STOP),
            button("play.svg", "toolbar_docker_run", DockerOperation::RUN)};
        services = widgets.addToolbarSelector(*this, right);
        const auto all = _T("toolbar_docker_all");
        services->setItems({all}, all);
        services->setEnabled(false);

        subscribe(DOCKER_STATE_CHANGED, projectId, [this, all](const auto &event) {
            const auto &state = event.payload;
            if (state.services != serviceNames) {
                serviceNames = state.services;
                std::vector<std::string> items{all};
                items.insert(items.end(), serviceNames.begin(), serviceNames.end());
                services->setItems(items, all);
            }
            const auto enabled = !serviceNames.empty() && !state.busy;
            services->setEnabled(enabled);
            for (const auto &control : buttons) {
                control->setEnabled(enabled);
            }
        });
        subscribe(WindowEvent::RESIZED, [this, id = context.window.id](const auto &event) {
            if (event.windowId == id) {
                resizeControls();
            }
        });
        resizeControls();
        ctx().events.push(DOCKER_REQUEST_STATE, projectId);
    }

    void DockerToolBar::onDetach() {
        Widget::onDetach();
        removeAll();
        services.reset();
        buttons = {};
        serviceNames.clear();
    }

    void DockerToolBar::resizeControls() {
        const auto aspect = getAspectRatio();
        const auto height = Theme::MAIN_TOOLBAR_ICON_SIZE;
        const auto width = height / aspect;
        const auto selectorWidth = Theme::TOOLBAR_SELECTOR_WIDTH / aspect;
        setSize(selectorWidth + width * buttons.size(), height);
        services->setSize(selectorWidth, height);
        for (const auto &control : buttons) {
            control->setSize(width, height);
        }
    }
}
