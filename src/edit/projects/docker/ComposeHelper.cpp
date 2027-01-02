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

module etabli.edit.projects.docker.compose_helper;

import std;
import etabli.edit.projects.docker.actions;
import etabli.edit.projects.docker.helper;
import etabli.locale;
import etabli.process_runner;

namespace etabli::edit {
    std::unique_ptr<ProcessRunner> ComposeHelper::readServices(
        const DockerHelper &docker,
        std::function<void(DockerServices)> onComplete) {
        const auto result = std::make_shared<DockerServices>();
        const auto errorMessage = _T("docker_compose_read_failed");
        return docker.services(
            [result](ProcessStreamType stream, const std::string &line) {
                if (line.empty()) {
                    return;
                }
                if (stream == ProcessStreamType::STDOUT) {
                    result->names.push_back(line);
                } else {
                    if (!result->error.empty()) {
                        result->error += '\n';
                    }
                    result->error += line;
                }
            },
            [result, onComplete = std::move(onComplete), errorMessage](int status) {
                if (status == 0) {
                    result->error.clear();
                } else {
                    result->names.clear();
                    if (result->error.empty()) {
                        result->error = errorMessage;
                    }
                }
                onComplete(std::move(*result));
            });
    }
}
