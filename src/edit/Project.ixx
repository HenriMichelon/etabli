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

export module etabli.edit.project;

import std;
import etabli.edit.launch_profiles;
import etabli.edit.launch_profile;
import etabli.edit.cmake_project;
import etabli.edit.docker_project;
import etabli.edit.flutter_project;
import etabli.edit.golang_project;
import etabli.edit.project_preferences;
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.dialog.search;
import etabli.edit.sources.text_search;
import etabli.types;

export namespace etabli::edit {
    using ProjectType = std::variant<
        std::shared_ptr<CMakeProject>,
        std::shared_ptr<GoProject>,
        std::shared_ptr<FlutterProject>,
        std::shared_ptr<DockerProject>>;

    class Project {
    public:
        Project(
            std::filesystem::path directory,
            std::shared_ptr<ProjectPreferences> preferences,
            std::vector<ProjectType> projects)
            : directory{std::move(directory)},
              preferences{std::move(preferences)},
              projects{std::move(projects)} {}

        const auto &getDirectory() const { return directory; }
        auto &getPreferences() { return *preferences; }
        const auto &getPreferences() const { return std::as_const(*preferences); }
        const auto &getProjects() const { return projects; }

        bool supportsRest() const {
            return std::ranges::any_of(projects, [](const ProjectType &project) {
                return std::visit(
                    [](const auto &instance) {
                        if constexpr (requires { instance->supportsRest(); }) {
                            return instance && instance->supportsRest();
                        }
                        return false;
                    },
                    project);
            });
        }

        ProjectSelection getProjectSelection(const ProjectType &project) const {
            return std::visit(
                [this](const auto &instance) {
                    const auto selection = [this](const auto &item) -> ProjectSelection {
                        const auto relative = item.getDirectory().lexically_relative(directory);
                        const auto path = (relative.empty() ? item.getDirectory() : relative).generic_u8string();
                        return {item.getTypeLabel(), {path.begin(), path.end()}};
                    };
                    if constexpr (requires { *instance; }) {
                        return selection(*instance);
                    } else {
                        return selection(instance);
                    }
                },
                project);
        }

        std::string getProjectLabel(const ProjectType &project) const {
            const auto selection = getProjectSelection(project);
            return selection.type + " (" + selection.relativePath + ")";
        }

        std::shared_ptr<LaunchProfiles> getLaunchProfiles(const ProjectType &project) {
            const auto selection = getProjectSelection(project);
            const auto key = std::pair{selection.type, selection.relativePath};
            if (const auto found = launchProfiles.find(key); found != launchProfiles.end()) {
                return found->second;
            }
            auto profiles = std::make_shared<LaunchProfiles>(
                preferences->getLaunchProfiles(selection),
                [preferences = preferences, selection](const LaunchProfileList &list) {
                    preferences->saveLaunchProfiles(selection, list);
                });
            launchProfiles.emplace(key, profiles);
            return profiles;
        }

        void search(
            SearchDialog::Kind kind,
            const std::string &query,
            const SearchProjectPreferences &options,
            const std::filesystem::path &scope,
            unique_id windowId,
            std::stop_token stop,
            std::map<
                std::filesystem::path,
                TextSearchDocument> buffers,
            std::optional<std::string> replacement,
            const SearchDialog::Reply &reply) const;
        SearchDialog::Results symbolResults(
            const std::vector<WorkspaceSymbol> &symbols,
            const std::string &query,
            const SearchProjectPreferences &options,
            unique_id windowId) const;

    private:
        std::filesystem::path directory;
        std::shared_ptr<ProjectPreferences> preferences;
        std::vector<ProjectType> projects;
        std::map<std::pair<std::string, std::string>, std::shared_ptr<LaunchProfiles>> launchProfiles;
    };
}
