module etabli.edit.cmake_project;

import std;
import etabli.context;
import etabli.deferred_actions;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.projects.cmake.actions;
import etabli.edit.projects.cmake.bottom_tabs;
import etabli.edit.projects.cmake.build_config;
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
import etabli.ui.core;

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
        return {config.cCompiler, config.cxxCompiler, config.generator};
    }

    void CMakeProject::setToolchain(const CMakeToolchain &toolchain) {
        auto config = cmake.getBuildConfig();
        config.cCompiler = toolchain.cCompiler;
        config.cxxCompiler = toolchain.cxxCompiler;
        config.generator = toolchain.generator;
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
        if (operation != Operation::IDLE || target.empty()) {
            return;
        }
        bool saved{};
        ctx().signals.fire(SAVE_MODIFIED_SOURCES, {windowId, saved});
        if (!saved) {
            return;
        }
        operation = Operation::BUILD;
        targetExecutables.insert_or_assign(target, std::nullopt);
        publishState();
        try {
            cmake.setBuildLineCallback(diagnosticOutput(false));
            cmake.build(target, completion());
        } catch (const std::exception &error) {
            fail(error);
        }
    }

    std::optional<std::filesystem::path> CMakeProject::executable() const {
        const auto found = targetExecutables.find(target);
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

    void CMakeProject::run() {
        const auto file = executable();
        if (operation != Operation::IDLE || !file) {
            return;
        }
        operation = Operation::RUN;
        publishState();
        try {
            const auto utf8 = file->u8string();
            const auto path = std::string{utf8.begin(), utf8.end()};
            std::string command;
#ifdef _WIN32
            command = '"' + path + '"';
#else
            std::ostringstream quoted;
            quoted << std::quoted(path);
            command = quoted.str();
#endif
            const auto output = [id = eventTarget.id](const ProcessStreamType stream, const std::string &line) {
                ctx().events.push(
                    CMAKE_OUTPUT,
                    {{stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO, line}},
                    id);
            };
            runProcess = std::make_unique<ProcessRunner>(
                command,
                getDirectory(),
                output,
                [done = completion()](int exitCode) { done(exitCode == 0); });
        } catch (const std::exception &error) {
            fail(error);
        }
    }

    void CMakeProject::debug() const {
        if (cmake.getBuildType() != BuildConfig::BUILD_TYPE_DEBUG) {
            return;
        }
        const auto file = executable();
        if (operation != Operation::IDLE || !file) {
            ctx().events.pushFrom(windowId, LOG_MESSAGE, {LogLevel::WARNING, _T("debug_no_target")});
            return;
        }
        const auto &config = cmake.getBuildConfig();
        const auto name = getDebuggerName();
        auto debuggerExecutable = config.debuggerExecutable;
        if (name != config.debugger) {
            debuggerExecutable = Debuggers::byName(name)->getDefaultExecutable();
        }
        ctx().events.push(CMAKE_DEBUG_TARGET, {*file, getDirectory(), name, debuggerExecutable}, eventTarget.id);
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
        if (operation == Operation::IDLE && std::ranges::find(targets, name) != targets.end()) {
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
        const auto canRun = idle && executable().has_value();
        ctx().events.push(
            CMAKE_STATE_CHANGED,
            {targets,
             target,
             Debuggers::names(),
             getDebuggerName(),
             cmake.getBuildType(),
             idle,
             canRun,
             canRun && cmake.getBuildType() == BuildConfig::BUILD_TYPE_DEBUG,
             !idle && !stopRequested},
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
                targetExecutables.erase(target);
                resolveExecutable(target);
            }
        }
        ctx().events.push(
            CMAKE_OUTPUT,
            {{success || cancelled ? LogLevel::INFO : LogLevel::ERROR,
              _T(cancelled ? "cmake_operation_cancelled"
                 : success ? "cmake_operation_succeeded"
                           : "cmake_operation_failed")}},
            eventTarget.id);
        if (pendingToolchain) {
            configure();
            return;
        }
        publishState();
    }

    void CMakeProject::fail(const std::exception &error) {
        ctx().events.push(CMAKE_OUTPUT, {{LogLevel::ERROR, error.what()}}, eventTarget.id);
        complete(false);
    }
}
