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

module etabli.edit.preferences;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.edit.events;
import etabli.json;
import etabli.log;
import etabli.utils;

namespace etabli::edit {
    namespace {
        bool isAvailableEditorTheme(const std::string &name) {
            if (name == "default") {
                return true;
            }
            if (name.empty() || name.find_first_of("/\\:") != std::string::npos ||
                name.find('\0') != std::string::npos) {
                return false;
            }
            std::error_code error;
            return std::filesystem::is_regular_file(getResourceDirectory() / "themes" / (name + ".json"), error);
        }
    }

    std::map<
        std::string,
        std::string>
    Preferences::getKeymapOverrides() const {
        std::map<std::string, std::string> overrides;
        try {
            const auto document = store.load();
            const auto keymap = document.getRoot()["keymap"];
            for (const auto &id : keymap.getKeys()) {
                const auto value = keymap[id];
                if (value.isString()) {
                    overrides.emplace(id, value.getString());
                }
            }
        } catch (const std::exception &error) {
            Log::warning("Could not load editor keymap: ", error.what());
        }
        return overrides;
    }

    bool Preferences::setKeymapOverrides(
        const std::map<
            std::string,
            std::string> &overrides) const {
        try {
            const auto document = store.load();
            const auto keymap = document.getRoot().setObject("keymap");
            for (const auto &[id, chord] : overrides) {
                keymap.set(id, chord);
            }
            store.save(document);
            return true;
        } catch (const std::exception &error) {
            Log::warning("Could not save editor keymap: ", error.what());
            return false;
        }
    }

    std::string Preferences::getEditorTheme() const {
        try {
            const auto document = store.load();
            const auto name = document.getRoot().getString("editorTheme", "etabli3d");
            if (isAvailableEditorTheme(name)) {
                return name;
            }
            setEditorTheme("default");
            return "default";
        } catch (const std::exception &error) {
            Log::warning("Could not load editor theme: ", error.what());
            return "default";
        }
    }

    void Preferences::setEditorTheme(const std::string &name) const {
        try {
            const auto document = store.load();
            document.getRoot().set("editorTheme", isAvailableEditorTheme(name) ? name : "default");
            store.save(document);
        } catch (const std::exception &error) {
            Log::warning("Could not save editor theme: ", error.what());
        }
    }

    double Preferences::getFontScale(
        const std::string &key,
        double fallback) const {
        try {
            const auto document = store.load();
            const auto value = document.getRoot()["fontScales"].getDouble(key, fallback);
            return std::isfinite(value) && value > 0.0 ? value : fallback;
        } catch (const std::exception &error) {
            Log::warning("Could not load font scale: ", error.what());
            return fallback;
        }
    }

    void Preferences::setFontScale(
        const std::string &key,
        double value) const {
        if (!std::isfinite(value) || value <= 0.0) {
            return;
        }
        try {
            const auto document = store.load();
            auto scales = document.getRoot()["fontScales"];
            if (!scales.isObject()) {
                scales = document.getRoot().setObject("fontScales");
            }
            scales.set(key, value);
            store.save(document);
        } catch (const std::exception &error) {
            Log::warning("Could not save font scale: ", error.what());
        }
    }

    namespace {
        constexpr std::size_t MAX_RECENT_PROJECTS{10};

        std::vector<std::string> readRecentProjects(const JsonValue &root) {
            std::vector<std::string> projects;
            const auto entries = root["recentProjects"];
            if (entries.isArray()) {
                for (const auto &entry : entries.getValues()) {
                    if (!entry.isString()) {
                        continue;
                    }
                    auto path = entry.getString();
                    if (path.empty() || std::ranges::contains(projects, path)) {
                        continue;
                    }
                    projects.push_back(std::move(path));
                    if (projects.size() == MAX_RECENT_PROJECTS) {
                        break;
                    }
                }
            }
            if (projects.empty()) {
                auto path = root.getString("lastProject", "");
                if (!path.empty()) {
                    projects.push_back(std::move(path));
                }
            }
            return projects;
        }

        constexpr std::array categoryKeys{
            std::pair{SymbolCategory::NAMESPACE, "namespace"},
            std::pair{SymbolCategory::TYPE, "type"},
            std::pair{SymbolCategory::FUNCTION, "function"},
            std::pair{SymbolCategory::VARIABLE, "variable"},
            std::pair{SymbolCategory::CONSTANT, "constant"},
            std::pair{SymbolCategory::VALUE, "value"},
            std::pair{SymbolCategory::EVENT, "event"},
        };
    }

    SourceTreeSettings Preferences::getSourceTreeSettings() const {
        SourceTreeSettings settings;
        try {
            const auto document = store.load();
            const auto tree = document.getRoot()["sourceTree"];
            const auto categories = tree["categories"];
            for (const auto &[category, key] : categoryKeys) {
                if (!categories.getBoolean(key, true)) {
                    settings.hiddenCategories.insert(category);
                }
            }
            settings.displayDetails = tree.getBoolean("details", true);
            settings.sortOrder = tree.getString("sort", "") == "alphabetical" ? SymbolSort::ALPHABETICAL
                                                                              : SymbolSort::CODE;
        } catch (const std::exception &error) {
            Log::warning("Could not load source tree settings: ", error.what());
        }
        return settings;
    }

    void Preferences::setSourceTreeSettings(const SourceTreeSettings &settings) const {
        try {
            const auto document = store.load();
            const auto tree = document.getRoot().setObject("sourceTree");
            const auto categories = tree.setObject("categories");
            for (const auto &[category, key] : categoryKeys) {
                categories.set(key, !settings.hiddenCategories.contains(category));
            }
            tree.set("details", settings.displayDetails);
            tree.set("sort", settings.sortOrder == SymbolSort::ALPHABETICAL ? "alphabetical" : "code");
            store.save(document);
        } catch (const std::exception &error) {
            Log::warning("Could not save source tree settings: ", error.what());
        }
        ctx().events.push(SOURCE_TREE_SETTINGS_CHANGED, settings);
    }

    std::filesystem::path Preferences::getLastProject() const {
        try {
            const auto document = store.load();
            const auto path = document.getRoot().getString("lastProject", "");
            return std::filesystem::path{std::u8string{path.begin(), path.end()}};
        } catch (const std::exception &error) {
            Log::warning("Could not load Edit preferences: ", error.what());
            return {};
        }
    }

    std::vector<std::string> Preferences::getRecentProjects() const {
        try {
            const auto document = store.load();
            return readRecentProjects(document.getRoot());
        } catch (const std::exception &error) {
            Log::warning("Could not load Edit preferences: ", error.what());
            return {};
        }
    }

    void Preferences::setLastProject(const std::filesystem::path &directory) const {
        try {
            const auto utf8 = directory.u8string();
            const std::string path{utf8.begin(), utf8.end()};
            const auto document = store.load();
            const auto root = document.getRoot();
            auto projects = readRecentProjects(root);
            std::erase(projects, path);
            projects.insert(projects.begin(), path);
            if (projects.size() > MAX_RECENT_PROJECTS) {
                projects.pop_back();
            }

            const auto entries = root.setArray("recentProjects");
            for (const auto &project : projects) {
                entries.add(project);
            }
            root.set("lastProject", path);
            store.save(document);
        } catch (const std::exception &error) {
            Log::warning("Could not save Edit preferences: ", error.what());
        }
    }

    DockedPanelDimensions Preferences::getDockedPanelDimensions(const DockedPanelDimensions defaults) const {
        try {
            const auto document = store.load();
            const auto root = document.getRoot();
            const auto sidebarWidth = root.getFloat("leftDockWidth", defaults.sidebarWidth);
            const auto bottomHeight = root.getFloat("bottomDockHeight", defaults.bottomHeight);
            return {
                std::isfinite(sidebarWidth) && sidebarWidth > 0.0f ? sidebarWidth : defaults.sidebarWidth,
                std::isfinite(bottomHeight) && bottomHeight > 0.0f ? bottomHeight : defaults.bottomHeight};
        } catch (const std::exception &error) {
            Log::warning("Could not load Edit dock dimensions: ", error.what());
            return defaults;
        }
    }

    void Preferences::setSidebarWidth(const float width) const { setDockDimension("leftDockWidth", width); }

    void Preferences::setBottomPanelHeight(const float height) const { setDockDimension("bottomDockHeight", height); }

    std::map<
        std::string,
        std::vector<std::string>>
    Preferences::getLanguageServerCommands() const {
        std::map<std::string, std::vector<std::string>> commands;
        try {
            const auto document = store.load();
            const auto servers = document.getRoot()["languageServers"];
            for (const auto &language : servers.getKeys()) {
                const auto entries = servers[language];
                if (!entries.isArray()) {
                    continue;
                }
                std::vector<std::string> command;
                for (const auto &argument : entries.getValues()) {
                    if (!argument.isString()) {
                        command.clear();
                        break;
                    }
                    command.push_back(argument.getString());
                }
                if (entries.getSize() == command.size()) {
                    commands.emplace(language, std::move(command));
                }
            }
        } catch (const std::exception &error) {
            Log::warning("Could not load language server preferences: ", error.what());
        }
        return commands;
    }

    void Preferences::setDockDimension(
        const std::string &key,
        const float value) const {
        try {
            const auto document = store.load();
            document.getRoot().set(key, value);
            store.save(document);
        } catch (const std::exception &error) {
            Log::warning("Could not save Edit dock dimensions: ", error.what());
        }
    }
}
