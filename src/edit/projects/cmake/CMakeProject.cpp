module etabli.edit.cmake_project;

import std;
import etabli.context;
import etabli.deferred_actions;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.project;
import etabli.edit.projects.cmake.actions;
import etabli.edit.projects.cmake.bottom_tabs;
import etabli.edit.projects.cmake.build_config;
import etabli.edit.projects.cmake.toolbar;
import etabli.edit.project_preferences;
import etabli.edit.sources.debug_actions;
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
import etabli.signal_manager;
import etabli.types;
import etabli.ui.core;
import etabli.window_event;

namespace etabli::edit {
    std::shared_ptr<Project> CMakeProject::detect(const std::filesystem::path &directory) {
        auto path = directory / "CMakeLists.txt";
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error)) {
            return {};
        }
        return std::shared_ptr<CMakeProject>{new CMakeProject{directory, std::move(path)}};
    }

    CMakeProject::CMakeProject(
        const std::filesystem::path &directory,
        std::filesystem::path cmakeListsPath)
        : Project{directory},
          cmakeListsPath{std::move(cmakeListsPath)},
          cmake{
              directory,
              BuildConfig::buildDirectory(BuildConfig::BUILD_TYPE_DEBUG)} {
        try {
            const PreferencesStore preferences{"etabli-edit", "preferences.json"};
            const auto document = preferences.load();
            BuildConfig::load(document.getRoot());
        } catch (const std::exception &error) {
            Log::warning("Could not load CMake build configurations: ", error.what());
        }
        cmake.setBuildConfig(BuildConfig::get(BuildConfig::DEFAULT_NAME));
    }

    CMakeProject::~CMakeProject() {
        cmake.stopConfigure();
        cmake.stopBuild();
    }

    void CMakeProject::attachBottomTabs(
        BottomPanel &panel,
        Context &context,
        const Theme &theme) {
        bottomTabs = std::make_unique<CMakeBottomTabs>(panel, context, theme, getDirectory(), getPreferences());
    }

    std::shared_ptr<ui::Widget> CMakeProject::createToolbar(
        Context &context,
        const Theme &theme) {
        if (toolbar) {
            return toolbar;
        }
        windowId = context.window.id;
        toolbar = std::make_shared<CMakeToolBar>(context, theme);
        const auto output = [id = windowId](const ProcessStreamType stream, const std::string &line) {
            const auto level = stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO;
            ctx().events.pushFrom(id, CMAKE_OUTPUT, {level, line});
        };
        cmake.setConfigureLineCallback(output);
        cmake.setBuildLineCallback(output);
        const auto action = [this](const auto &event, auto callback) {
            subscriptions.subscribe(event, [this, callback](const auto &message) {
                if (message.windowId == windowId) {
                    (this->*callback)();
                }
            });
        };
        action(CMAKE_CONFIGURE, &CMakeProject::configure);
        action(CMAKE_BUILD, &CMakeProject::build);
        action(CMAKE_RUN, &CMakeProject::run);
        action(CMAKE_DEBUG, &CMakeProject::debug);
        action(CMAKE_STOP, &CMakeProject::stop);
        subscriptions.subscribe(CMAKE_SELECT_TARGET, [this](const auto &event) {
            if (event.windowId == windowId) {
                selectTarget(event.payload);
            }
        });
        subscriptions.subscribe(KeyEvent::GLOBAL_SHORTCUT, [this](const auto &signal) {
            const auto &input = signal.payload;
            const auto &modifiers = input.key.modifiers;
            if (input.windowId != windowId || input.handled || input.key.code != KeyCode::f9 || modifiers.ctrl ||
                modifiers.alt || modifiers.shift || modifiers.super) {
                return;
            }
            input.handled = true;
            if (!std::exchange(breakpointKeyPressed, true)) {
                toggleBreakpointAtCaret();
            }
        });
        subscriptions.subscribe(KeyEvent::KEY_RELEASED, [this](const auto &event) {
            if (event.windowId == windowId && event.payload.code == KeyCode::f9) {
                breakpointKeyPressed = false;
            }
        });
        configure();
        return toolbar;
    }

    void CMakeProject::toggleBreakpointAtCaret() const {
        std::optional<SymbolLocation> location;
        ctx().signals.fire(QUERY_ACTIVE_SOURCE, {windowId, location});
        if (location) {
            const auto relative = location->path.lexically_relative(getDirectory());
            if (!relative.empty() && *relative.begin() != "..") {
                ctx().events.pushFrom(
                    windowId,
                    TOGGLE_DEBUG_BREAKPOINT,
                    {location->path.lexically_normal(), location->line + 1});
            }
        }
    }

    void CMakeProject::configure() {
        if (operation != Operation::IDLE) {
            return;
        }
        operation = Operation::CONFIGURE;
        targets.clear();
        target.clear();
        publishState();
        try {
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
            const auto output = [id = windowId](const ProcessStreamType stream, const std::string &line) {
                ctx().events.pushFrom(
                    id,
                    CMAKE_OUTPUT,
                    {stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO, line});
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
        const auto file = executable();
        if (operation != Operation::IDLE || !file) {
            ctx().events.pushFrom(windowId, LOG_MESSAGE, {LogLevel::WARNING, _T("debug_no_target")});
            return;
        }
        const auto &config = cmake.getBuildConfig();
        ctx().events.pushFrom(
            windowId,
            CMAKE_DEBUG_TARGET,
            {*file, getDirectory(), config.debugger, config.debuggerExecutable});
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
            getPreferences().setCMakeTarget(name);
            publishState();
        }
    }

    void CMakeProject::publishState() const {
        const auto idle = operation == Operation::IDLE;
        ctx().events.pushFrom(
            windowId,
            CMAKE_STATE_CHANGED,
            {targets, target, idle, idle && executable().has_value(), !idle && !stopRequested});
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
                const auto saved = getPreferences().getCMakeTarget();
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
        ctx().events.pushFrom(
            windowId,
            CMAKE_OUTPUT,
            {success || cancelled ? LogLevel::INFO : LogLevel::ERROR,
             _T(cancelled ? "cmake_operation_cancelled"
                : success ? "cmake_operation_succeeded"
                          : "cmake_operation_failed")});
        publishState();
    }

    void CMakeProject::fail(const std::exception &error) {
        ctx().events.pushFrom(windowId, CMAKE_OUTPUT, {LogLevel::ERROR, error.what()});
        complete(false);
    }
}
