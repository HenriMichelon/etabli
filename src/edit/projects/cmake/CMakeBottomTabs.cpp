module etabli.edit.projects.cmake.bottom_tabs;

import std;
import etabli.context;
import etabli.edit.project_preferences;
import etabli.event_manager;
import etabli.edit.context;
import etabli.edit.events;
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
import etabli.native_window;

namespace etabli::edit {
    CMakeBottomTabs::CMakeBottomTabs(
        BottomPanel &panel,
        Context &context,
        const Theme &theme,
        const std::filesystem::path &directory,
        ProjectPreferences &preferences)
        : output{std::make_shared<LogPanel>(
              theme,
              context.tooltipManager,
              false)},
          debugger{std::make_shared<DebugPanel>(
              theme,
              context.tooltipManager,
              directory,
              preferences,
              [windowId = context.window.id] { ctx().events.pushFrom(windowId, CMAKE_DEBUG); })} {
        panel.addProjectTab(output, "hammer.svg", _T("tab_cmake"));
        panel.addProjectTab(debugger, "bug.svg", _T("tab_debug"));

        const auto windowId = context.window.id;
        subscriptions.subscribe(CMAKE_OUTPUT, [this, windowId](const auto &event) {
            if (event.windowId == windowId) {
                output->append(event.payload);
            }
        });
        subscriptions.subscribe(SHOW_CMAKE_OUTPUT, [this, &panel, windowId](const auto &event) {
            if (event.windowId == windowId) {
                panel.showProjectTab(output);
            }
        });
        subscriptions.subscribe(CMAKE_DEBUG_TARGET, [this, &panel, windowId](const auto &event) {
            if (event.windowId == windowId) {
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
                        target.directory);
                });
            }
        });
    }
}
