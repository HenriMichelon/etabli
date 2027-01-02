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

module etabli.edit.golang_project;

import std;
import etabli.edit.launch_output_directory;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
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
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.panel.bottom;
import etabli.native_window;
import etabli.edit.ui.theme;
import etabli.types;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.locale;
import etabli.log;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.signal_manager;
import etabli.timer;
import etabli.timers;
import etabli.ui.core;
import etabli.ui.tooltip;

namespace etabli::edit {
    GoProject::GoProject(
        std::filesystem::path directory,
        std::filesystem::path workspace)
        : directory{std::move(directory)},
          workspace{std::move(workspace)},
          go{this->directory,
             this->workspace} {}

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
        windowId = context.window.id;
        this->preferences = &preferences;
        selectedCommand = preferences.getGoCommand(directory);
        output = std::make_shared<GoOutputPanel>(theme, context.tooltipManager);
        panel.addProjectTab(output, "golang.svg", _T("tab_go_output") + " — " + label);
        debugger = std::make_shared<DebugPanel>(theme, context.tooltipManager, directory, preferences, [this] {
            ctx().events.push(GO_DEBUG, selectedCommand, eventTarget.id);
        });
        panel.addProjectTab(debugger, "bug.svg", _T("tab_debug") + " — " + label);

        subscriptions.subscribe(GO_DEBUG, eventTarget.id, [this](const auto &event) {
            launchSelected(event.payload, true);
        });

        subscriptions.subscribe(GO_REQUEST_STATE, eventTarget.id, [this](const auto &) {
            if (!discovered && !discovery) {
                refreshCommands();
            } else {
                publishState();
            }
        });
        subscriptions.subscribe(GO_DISCOVERY_FINISHED, eventTarget.id, [this](const auto &event) {
            completeDiscovery(event.payload);
        });
        subscriptions.subscribe(GO_SELECT_COMMAND, eventTarget.id, [this](const auto &event) {
            if (active && (!launchProfiles || !launchProfiles->getSelected())) {
                selectCommand(event.payload);
            }
        });
        subscriptions.subscribe(GO_RUN, eventTarget.id, [this](const auto &event) {
            launchSelected(event.payload, false);
        });
        subscriptions.subscribe(SOURCE_CARET_MOVED, [this](const auto &event) {
            if (event.windowId == windowId && active && discovered && !discovery && commands.empty() &&
                (!launchProfiles || !launchProfiles->getSelected())) {
                publishState();
            }
        });
        subscriptions.subscribe(GO_BUILD_FINISHED, eventTarget.id, [this](const auto &event) {
            const auto &[name, code] = event.payload;
            const auto execution = executions.find(name);
            if (execution == executions.end()) {
                return;
            }
            if (code == 0 && !execution->second.stopping) {
                try {
                    startExecution(execution->second, false);
                    return;
                } catch (const std::exception &error) {
                    output->append(name, {LogLevel::ERROR, error.what()});
                }
            }
            ctx().events.push(GO_COMMAND_EXIT, {name, code == 0 ? 1 : code}, eventTarget.id);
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
                if (reloadProfile && reloadProfile->target == name) {
                    run(*reloadProfile, false);
                } else {
                    publishState();
                }
            } else {
                publishState();
            }
        });

        try {
            watcher = std::make_unique<DirectoryWatcher>(
                directory,
                DirectoryWatcher::Options{.ignoredPaths = {".git/"}});
        } catch (const std::exception &error) {
            Log::warning("Go directory watcher: ", error.what());
        }
        pollChanges();
    }

    void GoProject::bindLaunchProfiles(const std::shared_ptr<LaunchProfiles> &profiles) {
        if (!launchProfiles) {
            launchProfiles = profiles;
            subscriptions.subscribe(LAUNCH_PROFILES_CHANGED, profiles->getEventId(), [this](const auto &) {
                publishState();
            });
        }
    }

    LaunchProfileOptions GoProject::getLaunchProfileOptions() const {
        return {
            .kind = LaunchProjectKind::GO,
            .defaults = {.target = selectedCommand, .directory = directory},
            .targets = commands};
    }

    std::optional<LaunchProfile> GoProject::getActiveFileProfile() const {
        if (!discovered || discovery || !commands.empty() || (launchProfiles && launchProfiles->getSelected())) {
            return std::nullopt;
        }
        std::optional<SymbolLocation> source;
        ctx().signals.fire(QUERY_ACTIVE_SOURCE, {windowId, source});
        if (!source || source->path.extension() != ".go" ||
            source->path.filename().u8string().ends_with(u8"_test.go")) {
            return std::nullopt;
        }
        const auto relative = source->path.lexically_relative(directory);
        if (relative.empty() || *relative.begin() == "..") {
            return std::nullopt;
        }
        const auto path = source->path.u8string();
        return LaunchProfile{.target = std::string{path.begin(), path.end()}, .directory = source->path.parent_path()};
    }

    void GoProject::launchSelected(
        const std::string &name,
        const bool debug) {
        if (!active || discovery) {
            return;
        }
        try {
            if (!debug) {
                if (const auto file = getActiveFileProfile()) {
                    run(*file, true, true);
                    return;
                }
            }
            const auto defaults = LaunchProfile{.target = name, .directory = directory};
            auto profile = launchProfiles ? launchProfiles->resolve(defaults) : defaults;
            if (executions.contains(profile.target) || !std::ranges::binary_search(commands, profile.target)) {
                return;
            }
            if (profile.id.empty()) {
                selectCommand(profile.target);
            }
            if (debug) {
                bottomPanel->showProjectTab(debugger);
                debugger->start(directory, [this, &profile]() -> std::unique_ptr<DebugSession> {
                    return std::make_unique<DelveDebugSession>(directory, profile, workspace);
                });
            } else {
                reloadProfile = profile.reloadOnChange ? std::optional{profile} : std::nullopt;
                run(profile, true);
            }
        } catch (const std::exception &error) {
            ctx().events.pushFrom(windowId, LOG_MESSAGE, {LogLevel::ERROR, error.what()});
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
        const auto profile = launchProfiles ? launchProfiles->getSelected() : nullptr;
        const auto &target = profile ? profile->target : selectedCommand;
        const auto file = getActiveFileProfile();
        auto stopTarget = file && executions.contains(file->target) ? file->target : target;
        if (!profile && commands.empty() && !executions.empty() && !executions.contains(stopTarget)) {
            stopTarget = executions.begin()->first;
        }
        GoToolbarState state{
            .selection = target,
            .discovering = static_cast<bool>(discovery),
            .discoveryFailed = discoveryFailed,
            .canLaunch = !discovery && std::ranges::binary_search(commands, target) && !executions.contains(target),
            .stopTarget = std::move(stopTarget),
            .commandLocked = profile != nullptr,
            .canRunFile = file && !executions.contains(file->target)};
        for (const auto &name : commands) {
            const auto execution = executions.find(name);
            state.commands.push_back(
                {name,
                 execution != executions.end(),
                 execution != executions.end() && execution->second.stopping,
                 reloadProfile && reloadProfile->target == name});
        }
        for (const auto &[name, execution] : executions) {
            if (!std::ranges::binary_search(commands, name)) {
                state.commands.push_back(
                    {name, true, execution.stopping, reloadProfile && reloadProfile->target == name});
            }
        }
        ctx().events.push(GO_STATE_CHANGED, std::move(state), eventTarget.id);
    }

    void GoProject::refreshCommands() {
        if (discovery) {
            refreshPending = true;
            return;
        }
        try {
            discovery = go.discover([id = eventTarget.id](GoDiscovery result) {
                ctx().events.push(GO_DISCOVERY_FINISHED, std::move(result), id);
            });
        } catch (const std::exception &error) {
            completeDiscovery({{}, error.what()});
            return;
        }
        publishState();
    }

    void GoProject::completeDiscovery(const GoDiscovery &result) {
        discovery.reset();
        if (std::exchange(refreshPending, false)) {
            refreshCommands();
            return;
        }
        discovered = true;
        discoveryFailed = !result.error.empty();
        commands = result.commands;
        if (launchProfiles) {
            launchProfiles->notifyChoicesChanged();
        }
        if (discoveryFailed) {
            ctx().events.pushFrom(
                windowId,
                LOG_MESSAGE,
                {LogLevel::ERROR, std::vformat(_T("go_discovery_error"), std::make_format_args(result.error))});
        }
        if ((!discoveryFailed || !commands.empty()) && !std::ranges::binary_search(commands, selectedCommand) &&
            !executions.contains(selectedCommand)) {
            selectCommand(commands.empty() ? std::string{} : commands.front());
        }
        auto reload = std::exchange(reloadAfterDiscovery, {});
        if (reloadProfile && reload == reloadProfile->target && std::ranges::binary_search(commands, reload)) {
            reloadCommand(*reloadProfile);
        } else {
            publishState();
        }
    }

    void GoProject::reloadCommand(const LaunchProfile &profile) {
        if (const auto execution = executions.find(profile.target); execution != executions.end()) {
            pendingRestart = profile.target;
            if (!execution->second.stopping) {
                execution->second.stopping = true;
                execution->second.process->terminate();
            }
            publishState();
        } else {
            run(profile, false);
        }
    }

    void GoProject::pollChanges() {
        const auto batch = watcher ? watcher->takeChanges() : std::nullopt;
        const auto moduleChanged = batch &&
                                   (batch->rescan || std::ranges::any_of(batch->changes, [this](const auto &change) {
                                        if (change.directory) {
                                            return false;
                                        }
                                        if (change.path == "go.mod" || change.path == "go.sum") {
                                            return true;
                                        }
                                        if (!change.path.ends_with(".go")) {
                                            return false;
                                        }
                                        const auto relative = std::filesystem::path{
                                            std::u8string{change.path.begin(), change.path.end()}};
                                        for (auto parent = relative.parent_path(); !parent.empty();
                                             parent = parent.parent_path()) {
                                            auto error = std::error_code{};
                                            if (std::filesystem::is_regular_file(
                                                    directory / parent / "go.mod",
                                                    error)) {
                                                return false;
                                            }
                                        }
                                        return true;
                                    }));
        auto workspaceChanged = false;
        if (!workspace.empty()) {
            auto error = std::error_code{};
            const auto stamp = std::filesystem::last_write_time(workspace, error);
            const auto sum = std::filesystem::last_write_time(workspace.parent_path() / "go.work.sum", error);
            workspaceChanged = stamp != workspaceStamp || sum != workspaceSumStamp;
            workspaceStamp = stamp;
            workspaceSumStamp = sum;
        }
        if ((discovered || discovery) && (moduleChanged || workspaceChanged)) {
            if (reloadProfile) {
                reloadAfterDiscovery = reloadProfile->target;
            }
            refreshCommands();
        }
        watchTimer = ctx().timers.create(0.25f, [this] { pollChanges(); });
    }

    void GoProject::selectCommand(const std::string &name) {
        if (name != selectedCommand) {
            selectedCommand = name;
            if (!name.empty() && std::ranges::binary_search(commands, name)) {
                preferences->setGoCommand(directory, name);
            }
        }
    }

    void GoProject::run(
        const LaunchProfile &profile,
        const bool revealOutput,
        const bool activeFile) {
        const auto &name = profile.target;
        if (executions.contains(name) || (!activeFile && !std::ranges::binary_search(commands, name))) {
            publishState();
            return;
        }
        if (revealOutput) {
            bottomPanel->showProjectTab(output);
        }
        output->showCommand(name);
        try {
            auto execution = GoExecution{.profile = profile};
            const auto customDirectory = !activeFile && profile.directory != directory;
            if (customDirectory) {
                execution.artifactDirectory = std::make_unique<LaunchOutputDirectory>();
            }
            startExecution(execution, customDirectory);
            executions.emplace(name, std::move(execution));
        } catch (const std::exception &error) {
            output->append(name, {LogLevel::ERROR, error.what()});
        }
        publishState();
    }

    void GoProject::startExecution(
        GoExecution &execution,
        const bool build) {
#ifdef _WIN32
        constexpr auto executableName = "program.exe";
#else
        constexpr auto executableName = "program";
#endif
        const auto executable = execution.artifactDirectory ? execution.artifactDirectory->getPath() / executableName
                                                            : std::filesystem::path{};
        execution.process = go.run(
            execution.profile,
            executable,
            build,
            [id = eventTarget.id, name = execution.profile.target](ProcessStreamType stream, const std::string &line) {
                const auto level = stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO;
                ctx().events.push(GO_OUTPUT_LINE, {name, {level, line, line}}, id);
            },
            [id = eventTarget.id, name = execution.profile.target, build](int code) {
                ctx().events.push(build ? GO_BUILD_FINISHED : GO_COMMAND_EXIT, {name, code}, id);
            });
    }

    void GoProject::stop(const std::string &name) {
        if (!active) {
            return;
        }
        if (reloadProfile && reloadProfile->target == name) {
            reloadProfile.reset();
            pendingRestart.clear();
            reloadAfterDiscovery.clear();
        }
        if (const auto execution = executions.find(name);
            execution != executions.end() && !execution->second.stopping) {
            execution->second.stopping = true;
            execution->second.process->terminate();
        }
        publishState();
    }
}
