module etabli.edit.golang_project;

import std;
import etabli.context;
import etabli.directory_watcher;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.project_preferences;
import etabli.edit.projects.golang.actions;
import etabli.edit.projects.golang.debug.session;
import etabli.edit.projects.golang.helper;
import etabli.edit.projects.golang.output_panel;
import etabli.edit.projects.golang.toolbar;
import etabli.edit.sources.debug_panel;
import etabli.edit.sources.debug_session;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.theme;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.locale;
import etabli.log;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.timer;
import etabli.timers;
import etabli.ui.core;
import etabli.ui.tooltip;

namespace etabli::edit {
    GoProject::GoProject(std::filesystem::path directory)
        : directory{std::move(directory)},
          go{this->directory} {}

    GoProject::~GoProject() {
        if (watchTimer) {
            watchTimer->stop();
        }
    }

    void GoProject::attachBottomTabs(
        BottomPanel &panel,
        Context &context,
        const Theme &theme,
        ProjectPreferences &preferences,
        const std::string &label) {
        bottomPanel = &panel;
        this->preferences = &preferences;
        selectedCommand = preferences.getGoCommand(directory);
        output = std::make_shared<GoOutputPanel>(theme, context.tooltipManager);
        panel.addProjectTab(output, "golang.svg", _T("tab_go_output") + " — " + label);
        debugger = std::make_shared<DebugPanel>(theme, context.tooltipManager, directory, preferences, [this] {
            ctx().events.push(GO_DEBUG, selectedCommand, eventTarget.id);
        });
        panel.addProjectTab(debugger, "bug.svg", _T("tab_debug") + " — " + label);

        subscriptions.subscribe(GO_DEBUG, eventTarget.id, [this](const auto &event) {
            const auto &name = event.payload;
            if (!active || executions.contains(name) || !std::ranges::binary_search(commands, name)) {
                return;
            }
            selectCommand(name);
            bottomPanel->showProjectTab(debugger);
            debugger->start(directory, [this, &name]() -> std::unique_ptr<DebugSession> {
                return std::make_unique<DelveDebugSession>(directory, name);
            });
        });

        subscriptions.subscribe(GO_REQUEST_STATE, eventTarget.id, [this](const auto &) {
            refreshCommands();
            publishState();
        });
        subscriptions.subscribe(GO_SELECT_COMMAND, eventTarget.id, [this](const auto &event) {
            if (active) {
                selectCommand(event.payload);
            }
        });
        subscriptions.subscribe(GO_RUN, eventTarget.id, [this](const auto &event) {
            if (active && std::ranges::binary_search(commands, event.payload)) {
                selectCommand(event.payload);
                reloadEnabled = true;
                run(event.payload, true);
            }
        });
        subscriptions.subscribe(GO_STOP, eventTarget.id, [this](const auto &event) { stop(event.payload); });
        subscriptions.subscribe(GO_OUTPUT_LINE, eventTarget.id, [this](const auto &event) {
            output->append(event.payload.name, event.payload.message);
        });
        subscriptions.subscribe(GO_COMMAND_EXIT, eventTarget.id, [this](const auto &event) {
            const auto &[name, code] = event.payload;
            executions.erase(name);
            if (name == selectedCommand && !std::ranges::binary_search(commands, name)) {
                selectCommand(commands.empty() ? std::string{} : commands.front());
            }
            const auto level = code == 0 ? LogLevel::INFO : LogLevel::WARNING;
            output->append(name, {level, std::vformat(_T("go_command_exit"), std::make_format_args(code))});
            if (name == pendingRestart) {
                pendingRestart.clear();
                run(name, false);
            } else {
                publishState();
            }
        });

        try {
            watcher = std::make_unique<DirectoryWatcher>(
                directory,
                DirectoryWatcher::Options{.ignoredPaths = {".git/"}});
            pollChanges();
        } catch (const std::exception &error) {
            Log::warning("Go directory watcher: ", error.what());
        }
    }

    void GoProject::setProjectActive(bool selected) {
        if (active == selected) {
            return;
        }
        active = selected;
        debugger->setProjectActive(active);
        if (active) {
            bottomPanel->selectProjectTab(output);
        }
    }

    std::shared_ptr<ui::Widget> GoProject::createToolbar(
        Context &context,
        const Theme &theme) const {
        return std::make_shared<GoToolBar>(context, theme, eventTarget.id);
    }

    void GoProject::publishState() const {
        GoToolbarState state{.selection = selectedCommand};
        for (const auto &name : commands) {
            const auto execution = executions.find(name);
            state.commands.push_back(
                {name,
                 execution != executions.end(),
                 execution != executions.end() && execution->second.stopping,
                 reloadEnabled});
        }
        for (const auto &[name, execution] : executions) {
            if (!std::ranges::binary_search(commands, name)) {
                state.commands.push_back({name, true, execution.stopping, reloadEnabled});
            }
        }
        ctx().events.push(GO_STATE_CHANGED, std::move(state), eventTarget.id);
    }

    void GoProject::refreshCommands() {
        commands = go.detectCommands();
        if (!std::ranges::binary_search(commands, selectedCommand) && !executions.contains(selectedCommand)) {
            selectCommand(commands.empty() ? std::string{} : commands.front());
        }
    }

    void GoProject::pollChanges() {
        const auto batch = watcher->takeChanges();
        if (batch && std::ranges::any_of(batch->changes, [this](const auto &change) {
                if (change.directory || !change.path.ends_with(".go")) {
                    return false;
                }
                const std::filesystem::path relative{std::u8string{change.path.begin(), change.path.end()}};
                for (auto parent = relative.parent_path(); !parent.empty(); parent = parent.parent_path()) {
                    std::error_code error;
                    if (std::filesystem::is_regular_file(directory / parent / "go.mod", error)) {
                        return false;
                    }
                }
                return true;
            })) {
            const auto selection = selectedCommand;
            refreshCommands();
            if (reloadEnabled && !selection.empty() && std::ranges::binary_search(commands, selection)) {
                if (const auto execution = executions.find(selection); execution != executions.end()) {
                    pendingRestart = selection;
                    if (!execution->second.stopping) {
                        execution->second.stopping = true;
                        execution->second.process->terminate();
                    }
                    publishState();
                } else {
                    run(selection, false);
                }
            } else {
                publishState();
            }
        }
        watchTimer = ctx().timers.create(0.25f, [this] { pollChanges(); });
    }

    void GoProject::selectCommand(const std::string &name) {
        if (name != selectedCommand) {
            selectedCommand = name;
            pendingRestart.clear();
            if (!name.empty() && std::ranges::binary_search(commands, name)) {
                preferences->setGoCommand(directory, name);
            }
        }
    }

    void GoProject::run(
        const std::string &name,
        bool revealOutput) {
        if (executions.contains(name) || !std::ranges::binary_search(commands, name)) {
            publishState();
            return;
        }
        if (revealOutput) {
            bottomPanel->showProjectTab(output);
        }
        output->showCommand(name);
        try {
            auto process = go.run(
                name,
                [id = eventTarget.id, name](ProcessStreamType stream, const std::string &line) {
                    const auto level = stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO;
                    ctx().events.push(GO_OUTPUT_LINE, {name, {level, line, line}}, id);
                },
                [id = eventTarget.id, name](int code) { ctx().events.push(GO_COMMAND_EXIT, {name, code}, id); });
            executions.emplace(name, GoExecution{std::move(process)});
        } catch (const std::exception &error) {
            output->append(name, {LogLevel::ERROR, error.what()});
        }
        publishState();
    }

    void GoProject::stop(const std::string &name) {
        if (!active) {
            return;
        }
        reloadEnabled = false;
        pendingRestart.clear();
        if (const auto execution = executions.find(name);
            execution != executions.end() && !execution->second.stopping) {
            execution->second.stopping = true;
            execution->second.process->terminate();
        }
        publishState();
    }
}
