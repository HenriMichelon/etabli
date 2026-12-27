module etabli.edit.preferences;

import etabli.context;
import etabli.edit.events;
import etabli.json;
import etabli.log;

namespace etabli::edit {
    namespace {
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

    void Preferences::setLastProject(const std::filesystem::path &directory) const {
        try {
            const auto path = directory.u8string();
            const auto document = store.load();
            document.getRoot().set("lastProject", std::string{path.begin(), path.end()});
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
