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

export module etabli.edit.projects.golang.helper;

import std;
import etabli.edit.launch_profile;
import etabli.process_runner;

export namespace etabli::edit {
    struct GoDiscovery {
        std::vector<std::string> commands;
        std::string error;
    };

    class GoHelper {
    public:
        GoHelper(
            std::filesystem::path directory,
            std::filesystem::path workspace);

        std::unique_ptr<ProcessRunner> discover(std::function<void(GoDiscovery)> onDone) const;
        std::unique_ptr<ProcessRunner> run(
            const LaunchProfile &profile,
            const std::filesystem::path &executable,
            bool build,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;

    private:
        std::filesystem::path directory;
        std::filesystem::path workspace;
    };
}
