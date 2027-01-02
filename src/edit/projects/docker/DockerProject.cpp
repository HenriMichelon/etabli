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

module etabli.edit.docker_project;

import std;
import etabli.context;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.projects.docker.actions;
import etabli.edit.projects.docker.compose_helper;
import etabli.edit.projects.docker.helper;
import etabli.edit.projects.docker.logs_panel;
import etabli.edit.projects.docker.toolbar;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.theme;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.ui.core;

namespace etabli::edit {
    DockerProject::DockerProject(std::filesystem::path directory)
        : directory{std::move(directory)},
          docker{this->directory} {}

    void DockerProject::attachBottomTabs(
        BottomPanel &panel,
        Context &context,
        const Theme &theme,
        const std::string &label) {
        bottomPanel = &panel;
        windowId = context.window.id;
        logsPanel = std::make_shared<DockerLogsPanel>(theme, context.tooltipManager);
        panel.addProjectTab(logsPanel, "docker.svg", _T("tab_docker_logs") + " — " + label);

        subscriptions.subscribe(DOCKER_REQUEST_STATE, eventTarget.id, [this](const auto &) { publishState(); });
        subscriptions.subscribe(DOCKER_COMMAND, eventTarget.id, [this](const auto &event) { run(event.payload); });
        subscriptions.subscribe(DOCKER_SERVICES, eventTarget.id, [this](const auto &event) {
            readProcess.reset();
            services = event.payload.names;
            if (!event.payload.error.empty()) {
                reportError(event.payload.error);
            }
            if (active) {
                followLogs();
            }
            publishState();
        });
        subscriptions.subscribe(DOCKER_COMMAND_FINISHED, eventTarget.id, [this](const auto &event) {
            commandProcess.reset();
            if (event.payload != 0) {
                reportError(std::vformat(_T("docker_command_failed"), std::make_format_args(event.payload)));
            }
            if (active) {
                followLogs();
            }
            publishState();
        });
        subscriptions.subscribe(DOCKER_LOG_LINE, eventTarget.id, [this](const auto &event) {
            const auto &line = event.payload;
            if (active && line.generation == logGeneration) {
                logsPanel->append(line.service, line.message);
            }
        });
    }

    void DockerProject::setProjectActive(bool selected) {
        if (selected == active) {
            return;
        }
        active = selected;
        if (active) {
            bottomPanel->selectProjectTab(logsPanel);
            readServices();
        } else {
            ++logGeneration;
            logProcesses.clear();
        }
    }

    std::shared_ptr<ui::Widget> DockerProject::createToolbar(
        Context &context,
        const Theme &theme) const {
        return std::make_shared<DockerToolBar>(context, theme, eventTarget.id);
    }

    void DockerProject::readServices() {
        if (readProcess) {
            return;
        }
        services.clear();
        try {
            readProcess = ComposeHelper::readServices(docker, [id = eventTarget.id](DockerServices result) {
                ctx().events.push(DOCKER_SERVICES, std::move(result), id);
            });
        } catch (const std::exception &error) {
            reportError(error.what());
        }
        publishState();
    }

    void DockerProject::publishState() const {
        ctx().events.push(DOCKER_STATE_CHANGED, {services, readProcess || commandProcess}, eventTarget.id);
    }

    void DockerProject::run(DockerCommand command) {
        if (!active || readProcess || commandProcess || services.empty() ||
            (!command.service.empty() && std::ranges::find(services, command.service) == services.end())) {
            return;
        }
        try {
            commandProcess = docker.run(
                std::move(command),
                [windowId = windowId](ProcessStreamType stream, const std::string &line) {
                    const auto level = stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO;
                    ctx().events.pushFrom(windowId, LOG_MESSAGE, {level, line});
                },
                [id = eventTarget.id](int status) { ctx().events.push(DOCKER_COMMAND_FINISHED, status, id); });
        } catch (const std::exception &error) {
            reportError(error.what());
        }
        publishState();
    }

    void DockerProject::followLogs() {
        ++logGeneration;
        logProcesses.clear();
        logsPanel->setServices(services);
        for (const auto &service : services) {
            try {
                logProcesses.push_back(docker.logs(
                    service,
                    [id = eventTarget.id,
                     generation = logGeneration,
                     service](ProcessStreamType stream, const std::string &line) {
                        const auto level = stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO;
                        ctx().events.push(DOCKER_LOG_LINE, {generation, service, {level, line, line}}, id);
                    }));
            } catch (const std::exception &error) {
                logsPanel->append(service, {LogLevel::ERROR, error.what()});
            }
        }
    }

    void DockerProject::reportError(const std::string &message) const {
        ctx().events.pushFrom(windowId, LOG_MESSAGE, {LogLevel::ERROR, message});
    }
}
