module etabli.edit.project_preferences;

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

    std::vector<std::filesystem::path> ProjectPreferences::readPaths(const JsonValue array) {
        std::vector<std::filesystem::path> paths;
        if (array.isArray()) {
            for (const auto &entry : array.getValues()) {
                const auto value = entry.getString();
                if (value.empty() || value.find('\0') != std::string::npos) {
                    continue;
                }
                try {
                    const auto path = std::filesystem::path{std::u8string{value.begin(), value.end()}}
                                          .lexically_normal();
                    if (!path.empty() && !path.has_root_path() && path != "." && *path.begin() != "..") {
                        paths.push_back(path);
                    }
                } catch (const std::filesystem::filesystem_error &error) {
                    Log::warning("Could not read project preference path: ", error.what());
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
        node.set("project", options.searchApp);
        node.set("user", options.searchUser);
        const auto history = node.setArray("history");
        for (const auto &entry : options.history) {
            history.add(entry);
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
