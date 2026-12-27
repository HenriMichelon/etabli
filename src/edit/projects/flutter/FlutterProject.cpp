module etabli.edit.flutter_project;

import std;
import etabli.context;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.project_preferences;
import etabli.edit.projects.flutter.actions;
import etabli.edit.projects.flutter.debug.session;
import etabli.edit.projects.flutter.helper;
import etabli.edit.projects.flutter.toolbar;
import etabli.edit.sources.debug_panel;
import etabli.edit.sources.debug_session;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.theme;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.json;
import etabli.locale;
import etabli.log;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.timer;
import etabli.timers;
import etabli.ui.core;
import etabli.ui.tooltip;

namespace etabli::edit {
    FlutterProject::FlutterProject(std::filesystem::path directory)
        : directory{std::move(directory)},
          flutter{this->directory} {}

    FlutterProject::~FlutterProject() {
        if (stopTimer) {
            stopTimer->stop();
        }
    }

    void FlutterProject::attachBottomTabs(
        BottomPanel &panel,
        Context &context,
        const Theme &theme,
        ProjectPreferences &preferences,
        const std::string &label) {
        bottomPanel = &panel;
        logs = std::make_shared<LogPanel>(theme, context.tooltipManager, false);
        logsLabel = _T("tab_flutter_logs") + " — " + label;
        debugger = std::make_shared<DebugPanel>(theme, context.tooltipManager, directory, preferences, [this] {
            ctx().events.push(FLUTTER_COMMAND, {FlutterOperation::DEBUG, selectedDevice}, eventTarget.id);
        });
        panel.addProjectTab(debugger, "bug.svg", _T("tab_debug") + " — " + label);
        subscriptions.subscribe(FLUTTER_DEBUG_CLOSED, eventTarget.id, [this](const auto &) {
            debugging = false;
            publishState();
        });
        subscriptions.subscribe(FLUTTER_REQUEST_STATE, eventTarget.id, [this](const auto &) { refresh(); });
        subscriptions.subscribe(FLUTTER_COMMAND, eventTarget.id, [this](const auto &event) {
            dispatch(event.payload);
        });
        subscriptions.subscribe(FLUTTER_OUTPUT, eventTarget.id, [this](const auto &event) {
            receiveOutput(event.payload);
        });
        subscriptions.subscribe(FLUTTER_EXIT, eventTarget.id, [this](const auto &event) { complete(event.payload); });
        subscriptions.subscribe(FLUTTER_BUILD_EXIT, eventTarget.id, [this](const auto &event) {
            buildProcess.reset();
            const auto code = event.payload;
            append(
                code == 0 ? LogLevel::INFO : LogLevel::ERROR,
                std::vformat(_T("flutter_build_exit"), std::make_format_args(code)));
            publishState();
        });
        subscriptions.subscribe(FLUTTER_DEVICES, eventTarget.id, [this](const auto &event) {
            discovery.reset();
            const auto &result = event.payload;
            if (result.parsed) {
                devices = result.devices;
                if (!std::ranges::contains(devices, selectedDevice, &FlutterDevice::id)) {
                    selectedDevice = devices.empty() ? std::string{} : devices.front().id;
                }
            } else if (result.exitCode != 0) {
                append(
                    LogLevel::ERROR,
                    std::vformat(_T("flutter_discovery_failed"), std::make_format_args(result.exitCode)));
            } else {
                append(LogLevel::ERROR, _T("flutter_discovery_invalid"));
            }
            publishState();
        });
    }

    void FlutterProject::setProjectActive(bool selected) {
        if (active == selected) {
            return;
        }
        active = selected;
        debugger->setProjectActive(active);
        if (active) {
            logs->setVisible(false);
            bottomPanel->addProjectTab(logs, "flutter.svg", logsLabel);
            bottomPanel->selectProjectTab(logs);
        } else {
            bottomPanel->removeProjectTab(logs);
        }
    }

    std::shared_ptr<ui::Widget> FlutterProject::createToolbar(
        Context &context,
        const Theme &theme) const {
        return std::make_shared<FlutterToolBar>(context, theme, eventTarget.id);
    }

    void FlutterProject::publishState() const {
        ctx().events.push(
            FLUTTER_STATE_CHANGED,
            {devices,
             selectedDevice,
             static_cast<bool>(discovery),
             static_cast<bool>(session),
             stopping,
             started && !stopping && !hotRestartRequest,
             static_cast<bool>(buildProcess),
             debugging},
            eventTarget.id);
    }

    void FlutterProject::dispatch(const FlutterCommand &command) {
        if (!active || debugging) {
            return;
        }
        switch (command.operation) {
        case FlutterOperation::REFRESH:
            refresh();
            break;
        case FlutterOperation::SELECT:
            if (std::ranges::contains(devices, command.device, &FlutterDevice::id)) {
                selectedDevice = command.device;
                publishState();
            }
            break;
        case FlutterOperation::RUN:
            if (!session && !discovery && !buildProcess &&
                std::ranges::contains(devices, command.device, &FlutterDevice::id)) {
                selectedDevice = command.device;
                bottomPanel->showProjectTab(logs);
                launch(command.device);
            }
            break;
        case FlutterOperation::DEBUG:
            if (!session && !discovery && !buildProcess &&
                std::ranges::contains(devices, command.device, &FlutterDevice::id)) {
                debug(command.device);
            }
            break;
        case FlutterOperation::BUILD:
            if (const auto device = std::ranges::find(devices, command.device, &FlutterDevice::id);
                !session && !discovery && !buildProcess && device != devices.end() &&
                !FlutterHelper::buildTarget(device->platform).empty()) {
                selectedDevice = device->id;
                bottomPanel->showProjectTab(logs);
                build(*device);
            }
            break;
        case FlutterOperation::STOP:
            stop(false);
            break;
        case FlutterOperation::RESTART:
            stop(true);
            break;
        case FlutterOperation::HOT_RESTART:
            hotRestart();
            break;
        }
    }

    void FlutterProject::refresh() {
        if (active && !debugging && !discovery && !session && !buildProcess) {
            try {
                discovery = flutter.discover(
                    [id = eventTarget.id](ProcessStreamType stream, const std::string &line) {
                        ctx().events.push(FLUTTER_OUTPUT, {stream, line}, id);
                    },
                    [id = eventTarget.id](FlutterDiscovery result) {
                        ctx().events.push(FLUTTER_DEVICES, std::move(result), id);
                    });
            } catch (const std::exception &error) {
                append(LogLevel::ERROR, error.what());
            }
        }
        publishState();
    }

    void FlutterProject::launch(const std::string &device) {
        append(LogLevel::INFO, std::vformat(_T("flutter_launch"), std::make_format_args(device)));
        try {
            session = flutter.run(
                device,
                [id = eventTarget.id](ProcessStreamType stream, const std::string &line) {
                    ctx().events.push(FLUTTER_OUTPUT, {stream, line}, id);
                },
                [id = eventTarget.id](int code) { ctx().events.push(FLUTTER_EXIT, code, id); });
            runningDevice = device;
            nextRequestId = 0;
        } catch (const std::exception &error) {
            append(LogLevel::ERROR, error.what());
        }
        publishState();
    }

    void FlutterProject::debug(const std::string &device) {
        selectedDevice = device;
        bottomPanel->showProjectTab(debugger);
        debugger->start(directory, [this, &device]() -> std::unique_ptr<DebugSession> {
            auto session = std::make_unique<FlutterDebugSession>(directory, device, [id = eventTarget.id] {
                ctx().events.push(FLUTTER_DEBUG_CLOSED, id);
            });
            debugging = true;
            return session;
        });
        publishState();
    }

    void FlutterProject::build(const FlutterDevice &device) {
        const auto target = FlutterHelper::buildTarget(device.platform);
        append(LogLevel::INFO, std::vformat(_T("flutter_build_start"), std::make_format_args(target)));
        try {
            buildProcess = flutter.build(
                device.platform,
                [id = eventTarget.id](ProcessStreamType stream, const std::string &line) {
                    ctx().events.push(FLUTTER_OUTPUT, {stream, line}, id);
                },
                [id = eventTarget.id](int code) { ctx().events.push(FLUTTER_BUILD_EXIT, code, id); });
        } catch (const std::exception &error) {
            append(LogLevel::ERROR, error.what());
        }
        publishState();
    }

    void FlutterProject::stop(bool restart) {
        if (!session) {
            return;
        }
        restartPending = restart;
        if (stopping) {
            return;
        }
        stopping = true;
        if (!appId.empty() && FlutterHelper::send(*session, ++nextRequestId, "app.stop", appId)) {
            stopTimer = ctx().timers.create(ProcessRunner::TERMINATE_TIMEOUT.count(), [this] { session->terminate(); });
        } else {
            session->terminate();
        }
        publishState();
    }

    void FlutterProject::hotRestart() {
        if (!session || !started || stopping || hotRestartRequest || appId.empty()) {
            return;
        }
        const auto id = ++nextRequestId;
        if (FlutterHelper::send(*session, id, "app.restart", appId, true)) {
            hotRestartRequest = id;
        } else {
            append(LogLevel::ERROR, _T("flutter_hot_restart_failed"));
        }
        publishState();
    }

    void FlutterProject::complete(int code) {
        if (stopTimer) {
            stopTimer->stop();
            stopTimer.reset();
        }
        session.reset();
        const auto level = stopping || code == 0 ? LogLevel::INFO : LogLevel::ERROR;
        append(level, std::vformat(_T("flutter_exit"), std::make_format_args(code)));
        const auto device = std::exchange(runningDevice, {});
        appId.clear();
        started = false;
        stopping = false;
        hotRestartRequest.reset();
        if (std::exchange(restartPending, false)) {
            launch(device);
        } else {
            publishState();
        }
    }

    void FlutterProject::receiveOutput(const FlutterOutput &output) {
        if (!buildProcess && output.stream == ProcessStreamType::STDOUT && output.line.starts_with('[')) {
            const auto document = JsonDocument::tryParse(output.line);
            if (document && document->getRoot().isArray()) {
                for (const auto message : document->getRoot().getValues()) {
                    receiveMessage(message);
                }
                return;
            }
        }
        append(output.stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO, output.line);
    }

    void FlutterProject::receiveMessage(const JsonValue &message) {
        const auto event = message["event"].getString();
        const auto params = message["params"];
        if (event == "app.start") {
            appId = params["appId"].getString();
        } else if (event == "app.started") {
            appId = params["appId"].getString(appId);
            started = !appId.empty();
            publishState();
        } else if (event == "app.stop") {
            started = false;
            publishState();
        } else if (event == "app.log" || event == "daemon.log") {
            append(params["error"].getBoolean() ? LogLevel::ERROR : LogLevel::INFO, params["log"].getString());
        } else if (event == "app.webLaunchUrl") {
            append(LogLevel::INFO, params["url"].getString());
        } else if (event == "app.progress") {
            append(LogLevel::INFO, params["message"].getString());
        } else if (event == "app.warning") {
            append(LogLevel::WARNING, params["warning"].getString());
        } else if (event == "daemon.showMessage" || event == "daemon.logMessage") {
            const auto level = params["level"].getString();
            append(
                level == "error"     ? LogLevel::ERROR
                : level == "warning" ? LogLevel::WARNING
                                     : LogLevel::INFO,
                params["message"].getString());
        } else if (hotRestartRequest && message["id"].getInteger(-1) == *hotRestartRequest) {
            const auto result = message["result"];
            const auto error = message["error"];
            if (error.isValid() && !error.isNull()) {
                append(LogLevel::ERROR, error.getString(error["message"].getString(_T("flutter_hot_restart_failed"))));
            } else if (result["code"].getInteger(-1) != 0) {
                append(LogLevel::ERROR, result["message"].getString(_T("flutter_hot_restart_failed")));
            }
            hotRestartRequest.reset();
            publishState();
        }
    }

    void FlutterProject::append(
        LogLevel level,
        const std::string &line) const {
        if (!line.empty()) {
            logs->append({level, line, line});
        }
    }
}
