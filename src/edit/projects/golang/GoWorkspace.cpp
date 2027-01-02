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

module etabli.edit.projects.golang.workspace;

import std;
import etabli.process_options;
import etabli.context;
import etabli.edit.events;
import etabli.event_manager;
import etabli.json;
import etabli.locale;
import etabli.log;
import etabli.process_runner;

namespace etabli::edit {
    ProcessEnvironment goWorkspaceEnvironment(const std::filesystem::path &workspace) {
        if (workspace.empty()) {
            return {};
        }
        const auto path = workspace.u8string();
        return {{"GOWORK", std::string{path.begin(), path.end()}}};
    }

    std::vector<std::filesystem::path> readGoWorkspace(const std::filesystem::path &directory) {
        const auto workspace = directory / "go.work";
        auto modules = std::vector<std::filesystem::path>{};
        auto output = std::string{};
        auto errors = std::string{};
        auto completion = std::promise<int>{};
        auto result = completion.get_future();
        try {
            const auto process = ProcessRunner{
                "go work edit -json go.work",
                directory,
                [&errors](const ProcessStreamType stream, const std::string &line) {
                    if (stream == ProcessStreamType::STDERR) {
                        errors += line + '\n';
                    }
                },
                [&completion](const int code) { completion.set_value(code); },
                false,
                [&output](const std::string_view chunk) { output += chunk; },
                goWorkspaceEnvironment(workspace)};
            if (result.wait_for(std::chrono::seconds{3}) != std::future_status::ready) {
                throw std::runtime_error{"go work edit timed out"};
            }
            if (result.get() != 0) {
                throw std::runtime_error{errors.empty() ? "go work edit failed" : errors};
            }
            const auto document = JsonDocument::parse(output);
            const auto uses = document.getRoot()["Use"];
            if (uses.isArray()) {
                for (const auto &use : uses.getValues()) {
                    const auto name = use.getString("DiskPath", "");
                    if (name.empty()) {
                        continue;
                    }
                    auto error = std::error_code{};
                    const auto module = std::filesystem::canonical(
                        directory / std::filesystem::path{std::u8string{name.begin(), name.end()}},
                        error);
                    if (error || !std::filesystem::is_regular_file(module / "go.mod", error)) {
                        ctx().events.push(
                            LOG_MESSAGE,
                            {LogLevel::WARNING,
                             std::vformat(_T("go_workspace_module_missing"), std::make_format_args(name))});
                    } else if (std::ranges::find(modules, module) == modules.end()) {
                        modules.push_back(module);
                    }
                }
            }
        } catch (const std::exception &error) {
            const auto reason = std::string_view{error.what()};
            ctx().events.push(
                LOG_MESSAGE,
                {LogLevel::ERROR, std::vformat(_T("go_workspace_error"), std::make_format_args(reason))});
        }
        return modules;
    }
}
