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

module etabli.edit.project_preferences;

import std;
import etabli.edit.launch_profile;
import etabli.edit.projects.cmake.build_config;
import etabli.edit.sources.debug_actions;
import etabli.json;
import etabli.log;

namespace etabli::edit {
    ProjectPreferences::ProjectPreferences(const std::filesystem::path &directory) {
        if (directory.empty()) {
            return;
        }
        path = directory / ".edit" / "edit-preferences.json";
        try {
            if (std::filesystem::exists(path)) {
                document = JsonDocument::load(path);
                if (!document.getRoot().isObject()) {
                    document = JsonDocument{};
                }
            }
        } catch (const std::exception &error) {
            Log::warning("Could not load project preferences: ", error.what());
        }
    }

    std::optional<std::filesystem::path> ProjectPreferences::readRelativePath(const std::string &value) {
        if (value.empty() || value.find('\0') != std::string::npos) {
            return {};
        }
        try {
            const auto path = std::filesystem::path{std::u8string{value.begin(), value.end()}}.lexically_normal();
            if (!path.empty() && !path.has_root_path() && path != "." && *path.begin() != "..") {
                return path;
            }
        } catch (const std::filesystem::filesystem_error &error) {
            Log::warning("Could not read project preference path: ", error.what());
        }
        return {};
    }

    std::vector<std::filesystem::path> ProjectPreferences::readPaths(const JsonValue array) {
        std::vector<std::filesystem::path> paths;
        if (array.isArray()) {
            for (const auto &entry : array.getValues()) {
                if (auto path = readRelativePath(entry.getString())) {
                    paths.push_back(std::move(*path));
                }
            }
        }
        return paths;
    }

    OpenTabsProjectPreferences ProjectPreferences::getOpenTabs() const {
        return {readPaths(document.getRoot()["openTabs"]["sources"])};
    }

    void ProjectPreferences::saveOpenTabs(const OpenTabsProjectPreferences &tabs) {
        if (tabs.sources != getOpenTabs().sources) {
            writePaths(document.getRoot().setObject("openTabs").setArray("sources"), tabs.sources);
            dirty = true;
        }
    }

    std::set<std::filesystem::path> ProjectPreferences::getExpandedDirectories() const {
        const auto paths = readPaths(document.getRoot()["expandedDirectories"]);
        return {paths.begin(), paths.end()};
    }

    void ProjectPreferences::saveExpandedDirectories(const std::set<std::filesystem::path> &directories) {
        if (directories != getExpandedDirectories()) {
            writePaths(document.getRoot().setArray("expandedDirectories"), directories);
            dirty = true;
        }
    }

    SearchProjectPreferences ProjectPreferences::getSearchPreferences() const {
        const auto node = document.getRoot()["workspaceSearch"];
        SearchProjectPreferences options;
        options.wholeWord = node.getBoolean("wholeWord", false);
        options.matchCase = node.getBoolean("matchCase", false);
        options.regex = node.getBoolean("regex", false);
        options.searchApp = node.getBoolean("project", true);
        options.searchUser = node.getBoolean("user", true);
        for (const auto &value : node["history"].getValues()) {
            if (value.isString()) {
                options.history.push_back(value.getString());
            }
        }
        return options;
    }

    void ProjectPreferences::saveSearchPreferences(
        const std::string &query,
        SearchProjectPreferences options) {
        constexpr std::size_t historyLimit = 10;
        if (!query.empty()) {
            std::erase(options.history, query);
            options.history.insert(options.history.begin(), query);
        }
        if (options.history.size() > historyLimit) {
            options.history.resize(historyLimit);
        }
        const auto node = document.getRoot().setObject("workspaceSearch");
        node.set("wholeWord", options.wholeWord);
        node.set("matchCase", options.matchCase);
        node.set("regex", options.regex);
        node.set("project", options.searchApp);
        node.set("user", options.searchUser);
        const auto history = node.setArray("history");
        for (const auto &entry : options.history) {
            history.add(entry);
        }
        dirty = true;
        save();
    }

    ProjectSelection ProjectPreferences::getSelectedProject() const {
        const auto selection = document.getRoot()["selectedProject"];
        return {selection.getString("type", ""), selection.getString("path", "")};
    }

    void ProjectPreferences::setSelectedProject(const ProjectSelection &selection) {
        if (selection != getSelectedProject()) {
            const auto entry = document.getRoot().setObject("selectedProject");
            entry.set("type", selection.type);
            entry.set("path", selection.relativePath);
            dirty = true;
            save();
        }
    }

    std::string ProjectPreferences::getCMakeTarget() const { return document.getRoot().getString("cmakeTarget", ""); }

    void ProjectPreferences::setCMakeTarget(const std::string &target) {
        if (target != getCMakeTarget()) {
            document.getRoot().set("cmakeTarget", target);
            dirty = true;
            save();
        }
    }

    std::string ProjectPreferences::getCMakeDebugger() const {
        return document.getRoot().getString("cmakeDebugger", "");
    }

    void ProjectPreferences::setCMakeDebugger(const std::string &name) {
        if (name != getCMakeDebugger()) {
            document.getRoot().set("cmakeDebugger", name);
            dirty = true;
            save();
        }
    }

    std::string ProjectPreferences::getCMakeBuildType() const {
        return document.getRoot().getString("cmakeBuildType", "");
    }

    void ProjectPreferences::setCMakeBuildType(const std::string &buildType) {
        if (buildType != getCMakeBuildType()) {
            document.getRoot().set("cmakeBuildType", buildType);
            dirty = true;
            save();
        }
    }

    CMakeToolchain ProjectPreferences::getCMakeToolchain(
        const std::filesystem::path &directory,
        const CMakeToolchain &defaults) const {
        const auto entry = document.getRoot()["cmakeToolchains"][getProjectKey(directory)];
        auto toolchain = CMakeToolchain{
            entry.getString("cCompiler", defaults.cCompiler),
            entry.getString("cxxCompiler", defaults.cxxCompiler),
            entry.getString("generator", defaults.generator),
            defaults.environment};
        const auto environment = entry["environment"];
        if (environment.isObject()) {
            toolchain.environment.clear();
            for (const auto &name : environment.getKeys()) {
                const auto value = environment[name];
                if (value.isString()) {
                    toolchain.environment.emplace(name, value.getString());
                }
            }
        }
#ifdef _WIN32
        if (toolchain.generator == BuildConfig::GENERATOR_NINJA && toolchain.cCompiler.empty() &&
            toolchain.cxxCompiler.empty()) {
            toolchain.cCompiler = defaults.cCompiler;
            toolchain.cxxCompiler = defaults.cxxCompiler;
            toolchain.generator = defaults.generator;
        }
#endif
        return toolchain;
    }

    void ProjectPreferences::setCMakeToolchain(
        const std::filesystem::path &directory,
        const CMakeToolchain &toolchain) {
        const auto root = document.getRoot();
        auto toolchains = root["cmakeToolchains"];
        if (!toolchains.isObject()) {
            toolchains = root.setObject("cmakeToolchains");
        }
        const auto entry = toolchains.setObject(getProjectKey(directory));
        entry.set("cCompiler", toolchain.cCompiler);
        entry.set("cxxCompiler", toolchain.cxxCompiler);
        entry.set("generator", toolchain.generator);
        const auto environment = entry.setObject("environment");
        for (const auto &[name, value] : toolchain.environment) {
            environment.set(name, value);
        }
        dirty = true;
        save();
    }

    std::string ProjectPreferences::getProjectKey(const std::filesystem::path &directory) const {
        const auto relative = directory.lexically_normal().lexically_relative(
            path.parent_path().parent_path().lexically_normal());
        const auto utf8 = (relative.empty() ? directory.lexically_normal() : relative).generic_u8string();
        return {utf8.begin(), utf8.end()};
    }

    std::string ProjectPreferences::getGoCommand(const std::filesystem::path &directory) const {
        const auto command = document.getRoot()["goCommands"].getString(getProjectKey(directory), "");
        if (command.empty() || command == "." || command.starts_with("./")) {
            return command;
        }
        return "./cmd/" + command;
    }

    void ProjectPreferences::setGoCommand(
        const std::filesystem::path &directory,
        const std::string &command) {
        if (path.empty() || command == getGoCommand(directory)) {
            return;
        }
        const auto root = document.getRoot();
        auto commands = root["goCommands"];
        if (!commands.isObject()) {
            commands = root.setObject("goCommands");
        }
        commands.set(getProjectKey(directory), command);
        dirty = true;
        save();
    }

    ProjectBreakpoints ProjectPreferences::loadDebugBreakpoints(const std::filesystem::path &directory) const {
        ProjectBreakpoints breakpoints;
        for (const auto &entry : document.getRoot()["debug"]["breakpoints"].getValues()) {
            const auto relative = readRelativePath(entry.getString("file"));
            if (!relative) {
                continue;
            }
            const auto file = (directory / *relative).lexically_normal();
            std::error_code error;
            if (!std::filesystem::is_regular_file(file, error)) {
                continue;
            }
            for (const auto &value : entry["lines"].getValues()) {
                const auto line = value.getInteger();
                if (line > 0 && std::in_range<std::size_t>(line)) {
                    breakpoints[file].insert(static_cast<std::size_t>(line));
                }
            }
        }
        return breakpoints;
    }

    void ProjectPreferences::saveDebugBreakpoints(
        const std::filesystem::path &directory,
        const ProjectBreakpoints &breakpoints) {
        const auto entries = document.getRoot().setObject("debug").setArray("breakpoints");
        for (const auto &[file, lines] : breakpoints) {
            const auto relative = file.lexically_relative(directory);
            if (relative.empty() || relative.has_root_path() || *relative.begin() == ".." || lines.empty()) {
                continue;
            }
            const auto utf8 = relative.generic_u8string();
            const auto entry = entries.addObject();
            entry.set("file", std::string{utf8.begin(), utf8.end()});
            const auto storedLines = entry.setArray("lines");
            for (const auto line : lines) {
                storedLines.add(line);
            }
        }
        dirty = true;
        save();
    }

    LaunchProfileList ProjectPreferences::getLaunchProfiles(const ProjectSelection &project) const {
        const auto group = document.getRoot()["launchProfiles"][project.type + ":" + project.relativePath];
        auto list = LaunchProfileList{.selected = group.getString("selected", "")};
        for (const auto &entry : group["profiles"].getValues()) {
            auto profile = LaunchProfile{
                .id = entry.getString("id", ""),
                .name = entry.getString("name", ""),
                .target = entry.getString("target", ""),
                .device = entry.getString("device", "")};
            if (profile.id.empty() || profile.name.empty() ||
                std::ranges::contains(list.profiles, profile.id, &LaunchProfile::id)) {
                continue;
            }
            const auto directory = entry.getString("directory", "");
            profile.directory = std::filesystem::path{std::u8string{directory.begin(), directory.end()}};
            for (const auto &value : entry["arguments"].getValues()) {
                if (value.isString()) {
                    profile.arguments.push_back(value.getString());
                }
            }
            const auto environment = entry["environment"];
            for (const auto &key : environment.getKeys()) {
                if (environment[key].isString()) {
                    profile.environment.emplace(key, environment[key].getString());
                }
            }
            profile.buildBeforeLaunch = entry.getBoolean("buildBeforeLaunch", false);
            profile.reloadOnChange = entry.getBoolean("reloadOnChange", true);
            list.profiles.push_back(std::move(profile));
        }
        if (!std::ranges::contains(list.profiles, list.selected, &LaunchProfile::id)) {
            list.selected.clear();
        }
        return list;
    }

    void ProjectPreferences::saveLaunchProfiles(
        const ProjectSelection &project,
        const LaunchProfileList &list) {
        const auto root = document.getRoot();
        auto profiles = root["launchProfiles"];
        if (!profiles.isObject()) {
            profiles = root.setObject("launchProfiles");
        }
        const auto group = profiles.setObject(project.type + ":" + project.relativePath);
        group.set("selected", list.selected);
        const auto entries = group.setArray("profiles");
        for (const auto &profile : list.profiles) {
            const auto entry = entries.addObject();
            entry.set("id", profile.id);
            entry.set("name", profile.name);
            entry.set("target", profile.target);
            entry.set("device", profile.device);
            const auto directory = profile.directory.generic_u8string();
            entry.set("directory", std::string{directory.begin(), directory.end()});
            const auto arguments = entry.setArray("arguments");
            for (const auto &argument : profile.arguments) {
                arguments.add(argument);
            }
            const auto environment = entry.setObject("environment");
            for (const auto &[name, value] : profile.environment) {
                environment.set(name, value);
            }
            entry.set("buildBeforeLaunch", profile.buildBeforeLaunch);
            entry.set("reloadOnChange", profile.reloadOnChange);
        }
        dirty = true;
        save();
    }

    void ProjectPreferences::save() {
        if (path.empty() || !dirty) {
            return;
        }
        auto temporaryPath = path;
        try {
            std::filesystem::create_directories(path.parent_path());
            temporaryPath += std::format(".{}.tmp", std::random_device{}());
            document.save(temporaryPath);
            std::filesystem::rename(temporaryPath, path);
            dirty = false;
        } catch (const std::exception &error) {
            if (temporaryPath != path) {
                std::error_code ignored;
                std::filesystem::remove(temporaryPath, ignored);
            }
            Log::warning("Could not save project preferences: ", error.what());
        }
    }
}
