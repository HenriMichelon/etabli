export module etabli.edit.project_preferences;

import std;
import etabli.json;

export namespace etabli::edit {
    struct OpenTabsProjectPreferences {
        std::vector<std::filesystem::path> sources;
    };

    class ProjectPreferences {
    public:
        ProjectPreferences(const std::filesystem::path &directory);

        OpenTabsProjectPreferences getOpenTabs() const;
        void saveOpenTabs(const OpenTabsProjectPreferences &tabs);
        std::set<std::filesystem::path> getExpandedDirectories() const;
        void saveExpandedDirectories(const std::set<std::filesystem::path> &directories);
        void save();

    private:
        std::filesystem::path path;
        JsonDocument document;
        bool dirty{false};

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
