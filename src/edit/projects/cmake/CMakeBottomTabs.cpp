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

module etabli.edit.projects.cmake.bottom_tabs;

import std;
import etabli.context;
import etabli.edit.project_preferences;
import etabli.event_handler_manager;
import etabli.event_manager;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.sources.lsp_types;
import etabli.native_window;
import etabli.edit.projects.cmake.actions;
import etabli.edit.projects.cmake.debug.debugger;
import etabli.edit.projects.cmake.debug.debugger_defaults;
import etabli.edit.projects.cmake.debug.debuggers;
import etabli.edit.projects.cmake.debug.native_session;
import etabli.edit.sources.debug_session;
import etabli.edit.sources.debug_panel;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.theme;
import etabli.event_subscriptions;
import etabli.locale;
import etabli.ui.core;
import etabli.ui.tooltip;

namespace etabli::edit {
    CMakeBottomTabs::CMakeBottomTabs(
        BottomPanel &panel,
        Context &context,
        const Theme &theme,
        const std::filesystem::path &directory,
        ProjectPreferences &preferences,
        EventId projectId,
        const std::string &label)
        : panel{panel},
          output{std::make_shared<LogPanel>(
              theme,
              context.tooltipManager,
              false)},
          debugger{std::make_shared<DebugPanel>(
              theme,
              context.tooltipManager,
              directory,
              preferences,
              [projectId] { ctx().events.push(CMAKE_DEBUG, projectId); })} {
        panel.addProjectTab(output, "hammer.svg", _T("tab_cmake") + " — " + label);
        panel.addProjectTab(debugger, "bug.svg", _T("tab_debug") + " — " + label);

        output->setOnSourceLink([windowId = context.window.id](const SymbolLocation &location) {
            ctx().events.pushFrom(windowId, NAVIGATE_SOURCE, location);
        });
        subscriptions.subscribe(CMAKE_OUTPUT, projectId, [this](const auto &event) {
            output->append(event.payload.message, event.payload.location);
        });
        subscriptions.subscribe(SHOW_CMAKE_OUTPUT, projectId, [this, &panel](const auto &) {
            panel.showProjectTab(output);
        });
        subscriptions.subscribe(CMAKE_DEBUG_TARGET, projectId, [this, &panel](const auto &event) {
            panel.showProjectTab(debugger);
            const auto &target = event.payload;
            debugger->start(target.directory, [&target]() -> std::unique_ptr<DebugSession> {
                registerDefaultDebuggers();
                const auto backend = Debuggers::byName(target.debugger);
                if (!backend) {
                    throw std::runtime_error(_T("debug_unknown_debugger"));
                }
                return std::make_unique<NativeDebugSession>(
                    backend,
                    target.debuggerExecutable,
                    target.executable,
                    target.profile.directory,
                    target.profile.arguments,
                    target.profile.environment);
            });
        });
    }

    void CMakeBottomTabs::setProjectActive(bool active) {
        debugger->setProjectActive(active);
        if (active) {
            panel.selectProjectTab(output);
        }
    }
}
