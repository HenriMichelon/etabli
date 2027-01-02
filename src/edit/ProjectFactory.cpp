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

module etabli.edit.project_factory;

import std;
import etabli.edit.cmake_project;
import etabli.edit.docker_project;
import etabli.edit.flutter_project;
import etabli.edit.golang_project;
import etabli.edit.projects.golang.workspace;
import etabli.edit.project;
import etabli.edit.project_preferences;

namespace etabli::edit {
    std::shared_ptr<Project> ProjectFactory::create(const std::filesystem::path &directory) {
        auto preferences = std::make_shared<ProjectPreferences>(directory);
        std::vector<ProjectType> projects;
        auto workspaceError = std::error_code{};
        const auto workspace = !directory.empty() &&
                                       std::filesystem::is_regular_file(directory / "go.work", workspaceError)
                                   ? directory / "go.work"
                                   : std::filesystem::path{};
        const auto scan = [&projects, &workspace](
                              const std::filesystem::path &path,
                              const std::shared_ptr<ProjectPreferences> &projectPreferences) {
            if (auto cmake = CMakeProject::detect(path, projectPreferences)) {
                projects.emplace_back(std::move(cmake));
            }

            std::error_code error;
            if (workspace.empty() && std::filesystem::is_regular_file(path / "go.mod", error)) {
                projects.emplace_back(std::make_shared<GoProject>(path));
            }
            if (std::filesystem::is_regular_file(path / "pubspec.yaml", error)) {
                projects.emplace_back(std::make_shared<FlutterProject>(path));
            }
            if (std::filesystem::is_regular_file(path / "compose.yaml", error)) {
                projects.emplace_back(std::make_shared<DockerProject>(path));
            }
        };
        if (!directory.empty()) {
            scan(directory, preferences);
            if (!workspace.empty()) {
                for (const auto &module : readGoWorkspace(directory)) {
                    projects.emplace_back(std::make_shared<GoProject>(module, workspace));
                }
            }

            std::vector<std::filesystem::path> children;
            std::error_code error;
            const std::filesystem::directory_iterator end;
            for (std::filesystem::directory_iterator entry{directory, error}; !error && entry != end;
                 entry.increment(error)) {
                std::error_code statusError;
                if (entry->is_directory(statusError)) {
                    children.push_back(entry->path());
                }
            }
            std::ranges::sort(children);
            for (const auto &child : children) {
                scan(child, {});
            }
        }

        return std::make_shared<Project>(directory, std::move(preferences), std::move(projects));
    }
}
