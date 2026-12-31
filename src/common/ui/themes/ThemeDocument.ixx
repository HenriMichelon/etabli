export module etabli.ui.theme_document;

import std;
import etabli.geometry_2d;
import etabli.json;
import etabli.ui.core;
import etabli.ui.floating_window;

export namespace etabli::ui {
    struct ThemeInfo {
        std::string id;
        std::string name;
    };

    class ThemeDocument {
    public:
        static ThemeDocument load(std::string_view id);
        static std::vector<ThemeInfo> available();
        JsonValue getRoot() const;
        std::shared_ptr<Style> createStyle() const;
        FloatingWindowStyle createWorkbenchWindowStyle(const std::filesystem::path &iconDirectory) const;
        float size(const std::string &key) const;
        float fontScale() const;
        std::optional<float> fontSdfThreshold(const std::string &key) const;
        std::string icon(
            const std::string &application,
            const std::string &role) const;
        static std::optional<Color> readColor(
            const JsonValue &value,
            bool convertToLinear = true);
        static Color srgbToLinear(const Color &color);
        static std::string formatColor(const Color &color);

    private:
        JsonDocument document;

        ThemeDocument(JsonDocument document);
    };
}
