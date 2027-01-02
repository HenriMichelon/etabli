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

module etabli.edit.flutter_project;

import std;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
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
        panel.addProjectTab(logs, "flutter.svg", _T("tab_flutter_logs") + " — " + label);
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
                if (launchProfiles) {
                    launchProfiles->notifyChoicesChanged();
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

    void FlutterProject::bindLaunchProfiles(const std::shared_ptr<LaunchProfiles> &profiles) {
        if (!launchProfiles) {
            launchProfiles = profiles;
            subscriptions.subscribe(LAUNCH_PROFILES_CHANGED, profiles->getEventId(), [this](const auto &) {
                publishState();
            });
        }
    }

    LaunchProfileOptions FlutterProject::getLaunchProfileOptions() const {
        auto result = LaunchProfileOptions{
            .kind = LaunchProjectKind::FLUTTER,
            .defaults = {.target = "lib/main.dart", .device = selectedDevice, .directory = directory}};
        for (const auto &device : devices) {
            result.devices.emplace_back(device.id, device.name);
        }
        return result;
    }

    void FlutterProject::setProjectActive(bool selected) {
        if (active == selected) {
            return;
        }
        active = selected;
        debugger->setProjectActive(active);
        if (active) {
            bottomPanel->selectProjectTab(logs);
        }
    }

    std::shared_ptr<ui::Widget> FlutterProject::createToolbar(
        Context &context,
        const Theme &theme) const {
        return std::make_shared<FlutterToolBar>(context, theme, eventTarget.id);
    }

    void FlutterProject::publishState() const {
        const auto profile = launchProfiles ? launchProfiles->getSelected() : nullptr;
        const auto deviceLocked = profile && !profile->device.empty();
        const auto &device = deviceLocked ? profile->device : selectedDevice;
        auto error = std::error_code{};
        const auto canLaunch = std::ranges::contains(devices, device, &FlutterDevice::id) &&
                               (!profile || std::filesystem::is_regular_file(
                                                directory /
                                                    std::filesystem::path{
                                                        std::u8string{profile->target.begin(), profile->target.end()}},
                                                error));
        ctx().events.push(
            FLUTTER_STATE_CHANGED,
            {devices,
             device,
             static_cast<bool>(discovery),
             static_cast<bool>(session),
             stopping,
             started && !stopping && !hotRestartRequest,
             static_cast<bool>(buildProcess),
             debugging,
             canLaunch,
             deviceLocked},
            eventTarget.id);
    }

    void FlutterProject::dispatch(const FlutterCommand &command) {
        if (!active || debugging) {
            return;
        }
        const auto profile = launchProfiles ? launchProfiles->getSelected() : nullptr;
        const auto deviceLocked = profile && !profile->device.empty();
        const auto &deviceId = deviceLocked ? profile->device : command.device;
        switch (command.operation) {
        case FlutterOperation::REFRESH:
            refresh();
            break;
        case FlutterOperation::SELECT:
            if (!deviceLocked && std::ranges::contains(devices, command.device, &FlutterDevice::id)) {
                selectedDevice = command.device;
                publishState();
            }
            break;
        case FlutterOperation::RUN:
        case FlutterOperation::DEBUG:
            if (!session && !discovery && !buildProcess) {
                launchSelected(deviceId, command.operation == FlutterOperation::DEBUG);
            }
            break;
        case FlutterOperation::BUILD:
            if (const auto device = std::ranges::find(devices, deviceId, &FlutterDevice::id);
                !session && !discovery && !buildProcess && device != devices.end() &&
                !FlutterHelper::buildTarget(device->platform).empty()) {
                if (!deviceLocked) {
                    selectedDevice = device->id;
                }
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

    void FlutterProject::launchSelected(
        const std::string &device,
        const bool debugLaunch) {
        try {
            const auto defaults = LaunchProfile{.target = "lib/main.dart", .device = device, .directory = directory};
            auto profile = launchProfiles ? launchProfiles->resolve(defaults) : defaults;
            if (profile.device.empty()) {
                profile.device = device;
            }
            const auto entry = directory /
                               std::filesystem::path{std::u8string{profile.target.begin(), profile.target.end()}};
            if (!std::ranges::contains(devices, profile.device, &FlutterDevice::id) ||
                !std::filesystem::is_regular_file(entry)) {
                throw std::runtime_error(_T("launch_target_invalid"));
            }
            if (std::ranges::any_of(profile.arguments, [](const auto &argument) {
                    const auto option = std::string_view{argument}.substr(0, argument.find('='));
                    return option == "-d" || option == "--device-id" || option == "-t" || option == "--target" ||
                           option == "--no-machine" || option == "--" ||
                           ((option.starts_with("-d") || option.starts_with("-t")) && !option.starts_with("--"));
                })) {
                throw std::runtime_error(_T("launch_flutter_options_invalid"));
            }
            if (debugLaunch && std::ranges::any_of(profile.arguments, [](const auto &argument) {
                    return argument == "--release" || argument == "--profile" || argument == "--wasm";
                })) {
                throw std::runtime_error(_T("launch_flutter_debug_mode_invalid"));
            }
            const auto utf8 = entry.u8string();
            profile.target.assign(utf8.begin(), utf8.end());
            if (debugLaunch) {
                debug(profile);
            } else {
                bottomPanel->showProjectTab(logs);
                launch(profile);
            }
        } catch (const std::exception &error) {
            bottomPanel->showProjectTab(logs);
            append(LogLevel::ERROR, error.what());
        }
    }

    void FlutterProject::launch(const LaunchProfile &profile) {
        append(LogLevel::INFO, std::vformat(_T("flutter_launch"), std::make_format_args(profile.device)));
        try {
            session = flutter.run(
                profile,
                [id = eventTarget.id](ProcessStreamType stream, const std::string &line) {
                    ctx().events.push(FLUTTER_OUTPUT, {stream, line}, id);
                },
                [id = eventTarget.id](int code) { ctx().events.push(FLUTTER_EXIT, code, id); });
            runningProfile = profile;
            nextRequestId = 0;
        } catch (const std::exception &error) {
            append(LogLevel::ERROR, error.what());
        }
        publishState();
    }

    void FlutterProject::debug(const LaunchProfile &profile) {
        bottomPanel->showProjectTab(debugger);
        debugger->start(directory, [this, &profile]() -> std::unique_ptr<DebugSession> {
            auto session = std::make_unique<FlutterDebugSession>(directory, profile, [id = eventTarget.id] {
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
            const auto timeout = std::chrono::duration<float>{ProcessRunner::TERMINATE_TIMEOUT};
            stopTimer = ctx().timers.create(timeout.count(), [this] { session->terminate(); });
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
        const auto profile = std::exchange(runningProfile, {});
        appId.clear();
        started = false;
        stopping = false;
        hotRestartRequest.reset();
        if (std::exchange(restartPending, false) && profile) {
            launch(*profile);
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
