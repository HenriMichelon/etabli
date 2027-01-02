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

module etabli.edit.projects.golang.helper;

import std;
import etabli.edit.launch_profile;
import etabli.edit.projects.golang.workspace;
import etabli.json;
import etabli.process_runner;

namespace etabli::edit {
    GoHelper::GoHelper(
        std::filesystem::path directory,
        std::filesystem::path workspace)
        : directory{std::move(directory)},
          workspace{std::move(workspace)} {}

    std::unique_ptr<ProcessRunner> GoHelper::discover(std::function<void(GoDiscovery)> onDone) const {
        const auto output = std::make_shared<std::string>();
        const auto errors = std::make_shared<std::string>();
        return std::make_unique<ProcessRunner>(
            "go list -e -json ./...",
            directory,
            [errors](const ProcessStreamType stream, const std::string &line) {
                if (stream == ProcessStreamType::STDERR) {
                    *errors += line + '\n';
                }
            },
            [output, errors, root = directory, onDone = std::move(onDone)](const int code) {
                auto result = GoDiscovery{};
                try {
                    if (code != 0) {
                        result.error = errors->empty() ? std::format("go list exited with code {}", code) : *errors;
                    } else {
                        auto input = std::istringstream{std::move(*output)};
                        while ((input >> std::ws).peek() != std::char_traits<char>::eof()) {
                            const auto document = JsonDocument::parseNext(input);
                            const auto package = document.getRoot();
                            if (result.error.empty()) {
                                result.error = package["Error"].getString("Err", "");
                            }
                            if (package.getString("Name", "") != "main" || package.getBoolean("Incomplete", false)) {
                                continue;
                            }
                            const auto path = package.getString("Dir", "");
                            const auto relative = std::filesystem::path{std::u8string{path.begin(), path.end()}}
                                                      .lexically_relative(root);
                            if (relative.empty() || *relative.begin() == "..") {
                                continue;
                            }
                            const auto name = relative.generic_u8string();
                            result.commands.push_back(
                                relative == "." ? "." : "./" + std::string{name.begin(), name.end()});
                        }
                        std::ranges::sort(result.commands);
                        result.commands.erase(std::ranges::unique(result.commands).begin(), result.commands.end());
                    }
                } catch (const std::exception &error) {
                    result.error = error.what();
                }
                onDone(std::move(result));
            },
            false,
            [output](const std::string_view chunk) { output->append(chunk); },
            goWorkspaceEnvironment(workspace));
    }

    std::unique_ptr<ProcessRunner> GoHelper::run(
        const LaunchProfile &profile,
        const std::filesystem::path &executable,
        const bool build,
        ProcessRunner::LineCallback onLine,
        ProcessRunner::ExitCallback onExit) const {
        auto environment = profile.environment;
        if (!workspace.empty()) {
            const auto context = workspace.u8string();
            environment.insert_or_assign("GOWORK", std::string{context.begin(), context.end()});
        }
        const auto path = executable.u8string();
        auto command = std::vector<std::string>{};
        if (build) {
            command = {"go", "build", "-o", std::string{path.begin(), path.end()}, profile.target};
        } else {
            command = executable.empty() ? std::vector<std::string>{"go", "run", profile.target}
                                         : std::vector<std::string>{std::string{path.begin(), path.end()}};
            command.insert(command.end(), profile.arguments.begin(), profile.arguments.end());
        }
        return std::make_unique<ProcessRunner>(
            command,
            build ? directory : profile.directory,
            std::move(onLine),
            std::move(onExit),
            false,
            std::function<void(std::string_view)>{},
            std::move(environment));
    }
}
