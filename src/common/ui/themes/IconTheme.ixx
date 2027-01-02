export module etabli.ui.icon_theme;

import std;
import etabli.json;

export namespace etabli::ui {
    struct IconThemeInfo {
        std::string id;
        std::string name;
    };

    class IconTheme {
    public:
        static IconTheme load(
            const std::filesystem::path &directory,
            std::string_view id);
        static std::vector<IconThemeInfo> available(const std::filesystem::path &directory);
        std::filesystem::path resolve(const std::filesystem::path &name) const;
        std::string icon(
            const std::string &application,
            const std::string &role) const;

    private:
        std::filesystem::path directory;
        JsonDocument document;

        IconTheme(
            std::filesystem::path directory,
            JsonDocument document);
    };
}
