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

export module etabli.edit.projects.docker.helper;

import std;
import etabli.edit.projects.docker.actions;
import etabli.process_runner;

export namespace etabli::edit {
    class DockerHelper {
    public:
        DockerHelper(std::filesystem::path directory);

        std::unique_ptr<ProcessRunner> run(
            DockerCommand command,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;
        std::unique_ptr<ProcessRunner> logs(
            const std::string &service,
            ProcessRunner::LineCallback onLine) const;
        std::unique_ptr<ProcessRunner> services(
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;

    private:
        std::filesystem::path directory;

        std::unique_ptr<ProcessRunner> launch(
            const std::string &arguments,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;
    };
}
