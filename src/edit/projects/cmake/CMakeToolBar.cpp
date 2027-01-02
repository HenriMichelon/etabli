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

module etabli.edit.projects.cmake.toolbar;

import std;
import etabli.context;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.projects.cmake.actions;
import etabli.edit.projects.cmake.build_config;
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
    CMakeToolBar::CMakeToolBar(
        Context &context,
        const Theme &theme,
        EventId projectId)
        : context{context},
          theme{theme},
          projectId{projectId} {}

    void CMakeToolBar::onAttach() {
        Widget::onAttach();
        setDrawBackground(false);
        const Widgets widgets{theme};
        const auto id = context.window.id;
        constexpr auto right = ui::Alignment::RIGHTCENTER;
        const auto button = [&](const char *icon,
                                const char *label,
                                const Event<> &action,
                                bool showOutput,
                                const Event<> *shortcut = nullptr) {
            const auto control = widgets.addIconButton(*this, icon, right);
            context.tooltipManager.add(control, _T(label), true);
            const auto execute = [control, projectId = projectId, action = &action, showOutput](const auto &) {
                if (!control->isEnabled()) {
                    return;
                }
                if (showOutput) {
                    ctx().events.push(SHOW_CMAKE_OUTPUT, projectId);
                }
                ctx().events.push(*action, projectId);
            };
            subscribe(ui::UIEvent::OnClick, control->id, execute);
            if (shortcut) {
                subscribe(*shortcut, this->id, execute);
            }
            return control;
        };
        stop = button("square.svg", "toolbar_cmake_stop", CMAKE_STOP, false);
        debug = button("bug.svg", "toolbar_cmake_debug", CMAKE_DEBUG, false, &DEBUG_PROJECT);
        run = button("play.svg", "toolbar_cmake_run", CMAKE_RUN, true, &RUN_PROJECT);
        build = button("hammer.svg", "toolbar_cmake_build", CMAKE_BUILD, true, &BUILD_PROJECT);
        clean = button("broom.svg", "toolbar_cmake_clean", CMAKE_CLEAN, false);
        configure = button("cog.svg", "toolbar_cmake_configure", CMAKE_CONFIGURE, true);
        targets = widgets.addToolbarSelector(*this, right);
        targets->setPlaceHolder(_T("toolbar_cmake_target"));
        context.tooltipManager.add(targets, _T("toolbar_cmake_target"), true);
        subscribe(ui::UIEvent::OnSelectItem, targets->id, [this](const auto &) {
            ctx().events.push(CMAKE_SELECT_TARGET, targets->getSelectedItem(), projectId);
        });
        debuggers = widgets.addToolbarSelector(*this, right);
        debuggers->setPlaceHolder(_T("toolbar_cmake_debugger"));
        context.tooltipManager.add(debuggers, _T("toolbar_cmake_debugger"), true);
        subscribe(ui::UIEvent::OnSelectItem, debuggers->id, [this](const auto &) {
            ctx().events.push(CMAKE_SELECT_DEBUGGER, debuggers->getSelectedItem(), projectId);
        });
        buildTypes = widgets.addToolbarSelector(*this, right);
        buildTypes->setPlaceHolder(_T("toolbar_cmake_build_type"));
        context.tooltipManager.add(buildTypes, _T("toolbar_cmake_build_type"), true);
        subscribe(ui::UIEvent::OnSelectItem, buildTypes->id, [this](const auto &) {
            ctx().events.push(CMAKE_SELECT_BUILD_TYPE, buildTypes->getSelectedItem(), projectId);
        });
        subscribe(CMAKE_STATE_CHANGED, projectId, [this](const auto &event) { refreshControls(event.payload); });
        subscribe(WindowEvent::RESIZED, [this, id](const auto &event) {
            if (event.windowId == id) {
                resizeControls();
            }
        });
        resizeControls();
        refreshControls({});
        ctx().events.push(CMAKE_REQUEST_STATE, projectId);
    }

    void CMakeToolBar::onDetach() {
        Widget::onDetach();
        removeAll();
        targets.reset();
        debuggers.reset();
        buildTypes.reset();
        configure.reset();
        build.reset();
        clean.reset();
        run.reset();
        debug.reset();
        stop.reset();
    }

    void CMakeToolBar::resizeControls() {
        const auto aspect = getAspectRatio();
        const auto width = Theme::MAIN_TOOLBAR_ICON_SIZE / aspect;
        const auto selectorWidth = Theme::TOOLBAR_SELECTOR_WIDTH / aspect;
        const auto buttons = {configure, clean, build, run, debug, stop};
        setSize(selectorWidth * 3 + width * static_cast<float>(buttons.size()), Theme::MAIN_TOOLBAR_ICON_SIZE);
        for (const auto &selector : {targets, debuggers, buildTypes}) {
            selector->setSize(selectorWidth, Theme::MAIN_TOOLBAR_ICON_SIZE);
        }
        for (const auto &button : buttons) {
            button->setSize(width, Theme::MAIN_TOOLBAR_ICON_SIZE);
        }
    }

    void CMakeToolBar::refreshControls(const CMakeToolbarState &state) {
        targets->setItems({state.targets.begin(), state.targets.end()}, state.target);
        const auto targetAvailable = std::ranges::contains(state.targets, state.target);
        targets->setPlaceHolder(
            state.targetLocked && !state.target.empty() ? state.target : _T("toolbar_cmake_target"));
        targets->setEnabled(state.idle && !state.targetLocked && !state.targets.empty());
        debuggers->setItems(state.debuggers, state.debugger);
        debuggers->setEnabled(
            state.idle && state.buildType == BuildConfig::BUILD_TYPE_DEBUG && !state.debuggers.empty());
        buildTypes->setItems(BuildConfig::BUILD_TYPES, state.buildType);
        buildTypes->setEnabled(state.idle);
        configure->setEnabled(state.idle);
        build->setEnabled(state.idle && targetAvailable);
        clean->setEnabled(state.canClean);
        run->setEnabled(state.canRun);
        debug->setEnabled(state.canDebug);
        stop->setEnabled(state.canStop);
    }
}
