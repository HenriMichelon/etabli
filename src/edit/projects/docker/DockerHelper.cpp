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

module etabli.edit.projects.docker.helper;

import std;
import etabli.edit.projects.docker.actions;
import etabli.process_runner;

namespace etabli::edit {
    namespace {
        std::string serviceArgument(const std::string &service) {
            if (service.empty()) {
                return {};
            }
            constexpr std::string_view characters{"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-"};
            if (service.find_first_not_of(characters) != std::string::npos) {
                throw std::invalid_argument{"Invalid Docker Compose service name"};
            }
            return " -- " + service;
        }
    }

    DockerHelper::DockerHelper(std::filesystem::path directory) : directory{std::move(directory)} {}

    std::unique_ptr<ProcessRunner> DockerHelper::run(
        DockerCommand command,
        ProcessRunner::LineCallback onLine,
        ProcessRunner::ExitCallback onExit) const {
        std::string arguments;
        switch (command.operation) {
        case DockerOperation::RUN:
            arguments = "up -d";
            break;
        case DockerOperation::STOP:
            arguments = "stop";
            break;
        case DockerOperation::RESTART:
            arguments = "restart";
            break;
        }
        return launch(arguments + serviceArgument(command.service), std::move(onLine), std::move(onExit));
    }

    std::unique_ptr<ProcessRunner> DockerHelper::logs(
        const std::string &service,
        ProcessRunner::LineCallback onLine) const {
        return launch("logs --follow --tail 1000" + serviceArgument(service), std::move(onLine), {});
    }

    std::unique_ptr<ProcessRunner> DockerHelper::services(
        ProcessRunner::LineCallback onLine,
        ProcessRunner::ExitCallback onExit) const {
        return launch("config --services", std::move(onLine), std::move(onExit));
    }

    std::unique_ptr<ProcessRunner> DockerHelper::launch(
        const std::string &arguments,
        ProcessRunner::LineCallback onLine,
        ProcessRunner::ExitCallback onExit) const {
        return std::make_unique<ProcessRunner>(
            "docker compose --ansi never -f compose.yaml " + arguments,
            directory,
            std::move(onLine),
            std::move(onExit));
    }
}
