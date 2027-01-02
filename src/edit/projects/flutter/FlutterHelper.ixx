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

export module etabli.edit.projects.flutter.helper;

import std;
import etabli.edit.launch_profile;
import etabli.edit.projects.flutter.actions;
import etabli.process_runner;

export namespace etabli::edit {
    class FlutterHelper {
    public:
        FlutterHelper(std::filesystem::path directory);

        std::unique_ptr<ProcessRunner> discover(
            ProcessRunner::LineCallback onLine,
            std::function<void(FlutterDiscovery)> onComplete) const;
        std::unique_ptr<ProcessRunner> run(
            const LaunchProfile &profile,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;
        static std::string_view buildTarget(std::string_view platform);
        std::unique_ptr<ProcessRunner> build(
            std::string_view platform,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;
        static bool send(
            const ProcessRunner &process,
            int requestId,
            const char *method,
            const std::string &appId,
            bool hotRestart = false);

    private:
        std::filesystem::path directory;
    };
}
