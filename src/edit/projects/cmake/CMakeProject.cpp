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

module etabli.edit.cmake_project;

import std;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
import etabli.context;
import etabli.deferred_actions;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.projects.cmake.actions;
import etabli.edit.projects.cmake.bottom_tabs;
import etabli.edit.projects.cmake.build_config;
import etabli.edit.projects.cmake.commands;
import etabli.edit.projects.cmake.debug.debugger;
import etabli.edit.projects.cmake.debug.debugger_defaults;
import etabli.edit.projects.cmake.debug.debuggers;
import etabli.edit.projects.cmake.helper;
import etabli.edit.projects.cmake.diagnostics;
import etabli.edit.projects.cmake.toolbar;
import etabli.edit.project_preferences;
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.theme;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.json;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.preferences_store;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.signal_manager;
import etabli.types;
import etabli.ui.confirm_dialog;
import etabli.ui.core;
import etabli.ui.modal_dialog;

namespace etabli::edit {
    std::shared_ptr<CMakeProject> CMakeProject::detect(
        const std::filesystem::path &directory,
        std::shared_ptr<ProjectPreferences> preferences) {
        auto path = directory / "CMakeLists.txt";
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error)) {
            return {};
        }
        if (!preferences) {
            preferences = std::make_shared<ProjectPreferences>(directory);
        }
        return std::shared_ptr<CMakeProject>{new CMakeProject{directory, std::move(path), std::move(preferences)}};
    }

    CMakeProject::CMakeProject(
        const std::filesystem::path &directory,
        std::filesystem::path cmakeListsPath,
        std::shared_ptr<ProjectPreferences> preferences)
        : directory{directory},
          cmakeListsPath{std::move(cmakeListsPath)},
          preferences{std::move(preferences)},
          cmake{
              directory,
              BuildConfig::buildDirectory(BuildConfig::BUILD_TYPE_DEBUG)} {
        try {
            const PreferencesStore store{"etabli-edit", "preferences.json"};
            const auto document = store.load();
            BuildConfig::load(document.getRoot());
        } catch (const std::exception &error) {
            Log::warning("Could not load CMake build configurations: ", error.what());
        }
        cmake.setBuildConfig(BuildConfig::get(BuildConfig::DEFAULT_NAME));
        setToolchain(this->preferences->getCMakeToolchain(directory, getToolchain()));
        const auto buildType = this->preferences->getCMakeBuildType();
        if (std::ranges::contains(BuildConfig::BUILD_TYPES, buildType)) {
            setBuildType(buildType);
        }
        registerDefaultDebuggers();
    }

    CMakeProject::~CMakeProject() {
        cmake.stopConfigure();
        cmake.stopBuild();
    }

    void CMakeProject::attachBottomTabs(
        BottomPanel &panel,
        Context &context,
        const Theme &theme,
        const std::string &label) {
        windowId = context.window.id;
        bottomTabs = std::make_unique<CMakeBottomTabs>(
            panel,
            context,
            theme,
            directory,
            *preferences,
            eventTarget.id,
            label);

        const auto action = [this](const auto &event, auto callback) {
            subscriptions.subscribe(event, eventTarget.id, [this, callback](const auto &) { (this->*callback)(); });
        };
        action(CMAKE_CONFIGURE, &CMakeProject::configure);
        action(CMAKE_BUILD, &CMakeProject::build);
        action(CMAKE_CLEAN, &CMakeProject::confirmClean);
        action(CMAKE_RUN, &CMakeProject::run);
        action(CMAKE_DEBUG, &CMakeProject::debug);
        action(CMAKE_STOP, &CMakeProject::stop);
        action(CMAKE_REQUEST_STATE, &CMakeProject::publishState);
        subscriptions.subscribe(CMAKE_SELECT_TARGET, eventTarget.id, [this](const auto &event) {
            selectTarget(event.payload);
        });
        subscriptions.subscribe(CMAKE_SELECT_DEBUGGER, eventTarget.id, [this](const auto &event) {
            selectDebugger(event.payload);
        });
        subscriptions.subscribe(CMAKE_SELECT_BUILD_TYPE, eventTarget.id, [this](const auto &event) {
            selectBuildType(event.payload);
        });
    }

    void CMakeProject::bindLaunchProfiles(const std::shared_ptr<LaunchProfiles> &profiles) {
        if (!launchProfiles) {
            launchProfiles = profiles;
            subscriptions.subscribe(LAUNCH_PROFILES_CHANGED, profiles->getEventId(), [this](const auto &) {
                publishState();
            });
        }
    }

    LaunchProfileOptions CMakeProject::getLaunchProfileOptions() const {
        auto options = LaunchProfileOptions{
            .kind = LaunchProjectKind::CMAKE,
            .defaults = {.target = target, .directory = directory}};
        for (const auto &name : targets) {
            if (cmake.getTargetExecutable(name)) {
                options.targets.push_back(name);
            }
        }
        return options;
    }

    void CMakeProject::setProjectActive(bool active) { bottomTabs->setProjectActive(active); }

    std::shared_ptr<ui::Widget> CMakeProject::createToolbar(
        Context &context,
        const Theme &theme) {
        if (!toolbar) {
            toolbar = std::make_shared<CMakeToolBar>(context, theme, eventTarget.id);
            configure();
        }
        return toolbar;
    }

    CMakeToolchain CMakeProject::getToolchain() const {
        if (pendingToolchain) {
            return *pendingToolchain;
        }
        const auto &config = cmake.getBuildConfig();
        return {config.cCompiler, config.cxxCompiler, config.generator, config.environment};
    }

    void CMakeProject::setToolchain(const CMakeToolchain &toolchain) {
        auto config = cmake.getBuildConfig();
        config.cCompiler = toolchain.cCompiler;
        config.cxxCompiler = toolchain.cxxCompiler;
        config.generator = toolchain.generator;
        config.environment = toolchain.environment;
        cmake.setBuildConfig(config);
    }

    bool CMakeProject::applyToolchain(const CMakeToolchain &toolchain) {
        if (toolchain == getToolchain()) {
            return true;
        }
        preferences->setCMakeToolchain(directory, toolchain);
        pendingToolchain = toolchain;
        configure();
        return true;
    }

    ProcessRunner::LineCallback CMakeProject::diagnosticOutput(const bool configuring) const {
        return [id = eventTarget.id, source = directory, build = directory / cmake.getBuildDirectory(), configuring](
                   const ProcessStreamType stream,
                   const std::string &line) {
            const auto diagnostic = parseCMakeDiagnostic(line, source, build, configuring);
            const auto level = diagnostic                            ? diagnostic->level
                               : stream == ProcessStreamType::STDERR ? LogLevel::WARNING
                                                                     : LogLevel::INFO;
            ctx().events.push(
                CMAKE_OUTPUT,
                {{level, line}, diagnostic ? std::optional<SymbolLocation>{diagnostic->location} : std::nullopt},
                id);
        };
    }

    void CMakeProject::configure() {
        if (operation != Operation::IDLE) {
            return;
        }
        if (pendingToolchain) {
            setToolchain(*pendingToolchain);
            pendingToolchain.reset();
            targetExecutables.clear();
        }
        operation = Operation::CONFIGURE;
        targets.clear();
        target.clear();
        publishState();
        try {
            cmake.setConfigureLineCallback(diagnosticOutput(true));
            cmake.configureFileApi(completion());
        } catch (const std::exception &error) {
            fail(error);
        }
    }

    void CMakeProject::build() {
        const auto profile = launchProfiles ? launchProfiles->getSelected() : nullptr;
        buildTarget(profile ? profile->target : target);
    }

    bool CMakeProject::canClean() const {
        std::error_code error;
        return operation == Operation::IDLE && !cleanConfirmationPending &&
               std::filesystem::is_regular_file(directory / cmake.getBuildDirectory() / "CMakeCache.txt", error);
    }

    void CMakeProject::confirmClean() {
        if (!canClean() || !toolbar || !toolbar->isAttached()) {
            return;
        }
        auto buildType = cmake.getBuildType();
        const auto message = std::vformat(_T("cmake_confirm_clean"), std::make_format_args(buildType));
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            _T("toolbar_cmake_clean"),
            message,
            std::vector<std::string>{_T("toolbar_cmake_clean"), _T("dialog_cancel")},
            [owner = weak_from_this(), buildType](const int32 button) {
                if (const auto project = owner.lock()) {
                    project->cleanConfirmationPending = false;
                    if (button == ui::ConfirmDialog::BUTTON_CONFIRM) {
                        project->clean(buildType);
                    }
                    project->publishState();
                }
            });
        dialog->add(*toolbar);
        cleanConfirmationPending = true;
        publishState();
        dialog->show();
    }

    void CMakeProject::clean(const std::string &buildType) {
        if (!canClean() || buildType != cmake.getBuildType()) {
            return;
        }
        operation = Operation::CLEAN;
        ctx().events.push(SHOW_CMAKE_OUTPUT, eventTarget.id);
        try {
            cmake.setBuildLineCallback(diagnosticOutput(false));
            cmake.build("clean", completion());
        } catch (const std::exception &error) {
            fail(error);
        }
    }

    void CMakeProject::buildTarget(const std::string &name) {
        if (operation != Operation::IDLE || !std::ranges::contains(targets, name)) {
            return;
        }
        bool saved{};
        ctx().signals.fire(SAVE_MODIFIED_SOURCES, {windowId, saved});
        if (!saved) {
            pendingLaunch.reset();
            return;
        }
        operation = Operation::BUILD;
        buildingTarget = name;
        targetExecutables.insert_or_assign(name, std::nullopt);
        publishState();
        try {
            cmake.setBuildLineCallback(diagnosticOutput(false));
            cmake.build(buildingTarget, completion());
        } catch (const std::exception &error) {
            fail(error);
        }
    }

    std::optional<std::filesystem::path> CMakeProject::executable(const std::string &name) const {
        const auto found = targetExecutables.find(name);
        std::error_code error;
        if (found != targetExecutables.end() && found->second &&
            std::filesystem::is_regular_file(*found->second, error)) {
            return found->second;
        }
        return {};
    }

    bool CMakeProject::resolveExecutable(const std::string &name) {
        auto found = targetExecutables.find(name);
        if (found == targetExecutables.end()) {
            const auto path = cmake.getTargetExecutable(name);
            if (!path) {
                return false;
            }
            found = targetExecutables.emplace(name, path).first;
        }
        std::error_code error;
        return found->second && std::filesystem::is_regular_file(*found->second, error);
    }

    void CMakeProject::run() { launchSelected(false); }

    void CMakeProject::debug() { launchSelected(true); }

    void CMakeProject::launchSelected(const bool debug) {
        if (operation != Operation::IDLE || (debug && cmake.getBuildType() != BuildConfig::BUILD_TYPE_DEBUG)) {
            return;
        }
        try {
            const auto defaults = LaunchProfile{.target = target, .directory = directory};
            auto profile = launchProfiles ? launchProfiles->resolve(defaults) : defaults;
            if (!std::ranges::contains(targets, profile.target) || !cmake.getTargetExecutable(profile.target)) {
                throw std::runtime_error(_T("launch_target_invalid"));
            }
            if (profile.buildBeforeLaunch) {
                pendingDebug = debug;
                pendingLaunch = std::move(profile);
                ctx().events.push(SHOW_CMAKE_OUTPUT, eventTarget.id);
                buildTarget(pendingLaunch->target);
            } else {
                launch(profile, debug);
            }
        } catch (const std::exception &error) {
            ctx().events.push(SHOW_CMAKE_OUTPUT, eventTarget.id);
            fail(error);
        }
    }

    void CMakeProject::launch(
        const LaunchProfile &profile,
        const bool debug) {
        resolveExecutable(profile.target);
        const auto file = executable(profile.target);
        if (!file) {
            throw std::runtime_error(_T("debug_no_target"));
        }
        if (debug) {
            const auto &config = cmake.getBuildConfig();
            const auto name = getDebuggerName();
            const auto debuggerExecutable = name == config.debugger ? config.debuggerExecutable
                                                                    : Debuggers::byName(name)->getDefaultExecutable();
            ctx().events.push(
                CMAKE_DEBUG_TARGET,
                {*file, directory, name, debuggerExecutable, profile},
                eventTarget.id);
            return;
        }

        operation = Operation::RUN;
        publishState();
        const auto utf8 = file->u8string();
        auto command = std::vector<std::string>{std::string{utf8.begin(), utf8.end()}};
        command.insert(command.end(), profile.arguments.begin(), profile.arguments.end());
        const auto output = [id = eventTarget.id](const ProcessStreamType stream, const std::string &line) {
            ctx().events.push(
                CMAKE_OUTPUT,
                {{stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO, line}},
                id);
        };
        runProcess = std::make_unique<ProcessRunner>(
            command,
            profile.directory,
            output,
            [done = completion()](int exitCode) { done(exitCode == 0); },
            false,
            std::function<void(std::string_view)>{},
            profile.environment);
    }

    void CMakeProject::stop() {
        if (operation == Operation::IDLE || stopRequested) {
            return;
        }
        stopRequested = true;
        switch (operation) {
        case Operation::CONFIGURE:
            cmake.terminateConfigure();
            break;
        case Operation::BUILD:
        case Operation::CLEAN:
            cmake.terminateBuild();
            break;
        case Operation::RUN:
            runProcess->terminate();
            break;
        case Operation::IDLE:
            break;
        }
        publishState();
    }

    void CMakeProject::selectTarget(const std::string &name) {
        if (operation == Operation::IDLE && (!launchProfiles || !launchProfiles->getSelected()) &&
            std::ranges::contains(targets, name)) {
            target = name;
            resolveExecutable(target);
            preferences->setCMakeTarget(name);
            publishState();
        }
    }

    void CMakeProject::selectDebugger(const std::string &name) {
        if (operation == Operation::IDLE && cmake.getBuildType() == BuildConfig::BUILD_TYPE_DEBUG &&
            Debuggers::byName(name)) {
            preferences->setCMakeDebugger(name);
            publishState();
        }
    }

    std::string CMakeProject::getDebuggerName() const {
        const auto name = preferences->getCMakeDebugger();
        return Debuggers::byName(name) ? name : cmake.getBuildConfig().debugger;
    }

    void CMakeProject::selectBuildType(const std::string &buildType) {
        if (operation != Operation::IDLE || buildType == cmake.getBuildType() ||
            !std::ranges::contains(BuildConfig::BUILD_TYPES, buildType)) {
            return;
        }
        setBuildType(buildType);
        preferences->setCMakeBuildType(buildType);
        targetExecutables.clear();
        configure();
    }

    void CMakeProject::setBuildType(const std::string &buildType) {
        cmake.setBuildDirectory(BuildConfig::buildDirectory(buildType));
        cmake.setBuildType(buildType);
    }

    void CMakeProject::publishState() const {
        const auto idle = operation == Operation::IDLE;
        const auto profile = launchProfiles ? launchProfiles->getSelected() : nullptr;
        auto canRun = idle && executable(target).has_value();
        if (idle && profile && std::ranges::contains(targets, profile->target)) {
            const auto file = cmake.getTargetExecutable(profile->target);
            auto error = std::error_code{};
            canRun = file && (profile->buildBeforeLaunch || std::filesystem::is_regular_file(*file, error));
        } else if (profile) {
            canRun = false;
        }
        ctx().events.push(
            CMAKE_STATE_CHANGED,
            {targets,
             profile ? profile->target : target,
             Debuggers::names(),
             getDebuggerName(),
             cmake.getBuildType(),
             idle,
             canClean(),
             canRun,
             canRun && cmake.getBuildType() == BuildConfig::BUILD_TYPE_DEBUG,
             !idle && !stopRequested,
             profile != nullptr},
            eventTarget.id);
    }

    std::function<void(bool)> CMakeProject::completion() {
        return [owner = weak_from_this()](bool success) {
            ctx().defer.push([owner, success] {
                if (const auto project = owner.lock()) {
                    project->complete(success);
                }
            });
        };
    }

    void CMakeProject::complete(const bool success) {
        const auto previous = std::exchange(operation, Operation::IDLE);
        const auto cancelled = std::exchange(stopRequested, false);
        if (success && !cancelled) {
            if (previous == Operation::CONFIGURE) {
                std::erase_if(targetExecutables, [](const auto &entry) { return entry.second.has_value(); });
                targets = cmake.getTargets();
                targets.emplace_front(Commands::CMAKE_ALL_TARGET);
                const auto saved = preferences->getCMakeTarget();
                const auto projectName = getDirectory().filename().string();
                if (std::ranges::find(targets, saved) != targets.end()) {
                    target = saved;
                    resolveExecutable(target);
                } else if (std::ranges::find(targets, projectName) != targets.end() && resolveExecutable(projectName)) {
                    target = projectName;
                } else if (!targets.empty()) {
                    const auto runnable = std::ranges::find_if(targets, [this](const auto &name) {
                        return resolveExecutable(name);
                    });
                    target = runnable == targets.end() ? targets.front() : *runnable;
                }
            } else if (previous == Operation::BUILD) {
                targetExecutables.erase(buildingTarget);
                resolveExecutable(buildingTarget);
            }
        }
        ctx().events.push(
            CMAKE_OUTPUT,
            {{success || cancelled ? LogLevel::INFO : LogLevel::ERROR,
              _T(cancelled ? "cmake_operation_cancelled"
                 : success ? "cmake_operation_succeeded"
                           : "cmake_operation_failed")}},
            eventTarget.id);
        if (previous == Operation::CONFIGURE && launchProfiles) {
            launchProfiles->notifyChoicesChanged();
        }
        auto launchProfile = std::exchange(pendingLaunch, {});
        if (pendingToolchain) {
            configure();
            return;
        }
        if (success && !cancelled && launchProfile) {
            try {
                launch(*launchProfile, pendingDebug);
            } catch (const std::exception &error) {
                fail(error);
                return;
            }
        }
        publishState();
    }

    void CMakeProject::fail(const std::exception &error) {
        ctx().events.push(CMAKE_OUTPUT, {{LogLevel::ERROR, error.what()}}, eventTarget.id);
        complete(false);
    }
}
