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

export module etabli.edit.project_preferences;

import std;
import etabli.edit.launch_profile;
import etabli.edit.sources.debug_actions;
import etabli.json;
import etabli.process_options;

export namespace etabli::edit {
    struct OpenTabsProjectPreferences {
        std::vector<std::filesystem::path> sources;
    };

    struct SearchProjectPreferences {
        std::vector<std::string> history;
        bool wholeWord{};
        bool matchCase{};
        bool regex{};
        bool searchApp{true};
        bool searchUser{true};
    };

    struct ProjectSelection {
        std::string type;
        std::string relativePath;

        bool operator==(const ProjectSelection &) const = default;
    };

    struct CMakeToolchain {
        std::string cCompiler;
        std::string cxxCompiler;
        std::string generator;
        ProcessEnvironment environment;

        bool operator==(const CMakeToolchain &) const = default;
    };

    class ProjectPreferences {
    public:
        ProjectPreferences(const std::filesystem::path &directory);

        OpenTabsProjectPreferences getOpenTabs() const;
        void saveOpenTabs(const OpenTabsProjectPreferences &tabs);
        std::set<std::filesystem::path> getExpandedDirectories() const;
        void saveExpandedDirectories(const std::set<std::filesystem::path> &directories);
        SearchProjectPreferences getSearchPreferences() const;
        void saveSearchPreferences(
            const std::string &query,
            SearchProjectPreferences options);
        ProjectSelection getSelectedProject() const;
        void setSelectedProject(const ProjectSelection &selection);
        std::string getCMakeTarget() const;
        void setCMakeTarget(const std::string &target);
        std::string getCMakeDebugger() const;
        void setCMakeDebugger(const std::string &name);
        std::string getCMakeBuildType() const;
        void setCMakeBuildType(const std::string &buildType);
        CMakeToolchain getCMakeToolchain(
            const std::filesystem::path &directory,
            const CMakeToolchain &defaults) const;
        void setCMakeToolchain(
            const std::filesystem::path &directory,
            const CMakeToolchain &toolchain);
        std::string getGoCommand(const std::filesystem::path &directory) const;
        void setGoCommand(
            const std::filesystem::path &directory,
            const std::string &command);
        ProjectBreakpoints loadDebugBreakpoints(const std::filesystem::path &directory) const;
        void saveDebugBreakpoints(
            const std::filesystem::path &directory,
            const ProjectBreakpoints &breakpoints);
        LaunchProfileList getLaunchProfiles(const ProjectSelection &project) const;
        void saveLaunchProfiles(
            const ProjectSelection &project,
            const LaunchProfileList &profiles);
        void save();

    private:
        std::filesystem::path path;
        JsonDocument document;
        bool dirty{false};

        std::string getProjectKey(const std::filesystem::path &directory) const;
        static std::optional<std::filesystem::path> readRelativePath(const std::string &value);
        static std::vector<std::filesystem::path> readPaths(JsonValue array);
        static void writePaths(
            JsonValue array,
            const std::ranges::input_range auto &paths) {
            for (const auto &path : paths) {
                const auto utf8 = path.generic_u8string();
                array.add(std::string{utf8.begin(), utf8.end()});
            }
        }
    };
}
