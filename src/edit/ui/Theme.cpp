module etabli.edit.ui.theme;

import std;
import etabli.json;

namespace etabli::edit {
    Theme Theme::load() {
        Theme theme;
        std::ifstream stream{ETABLI_EDIT_THEME_PATH};
        if (!stream) {
            return theme;
        }

        const auto document = JsonDocument::parse(stream);
        if (const auto sizes = document.getRoot()["sizes"]; sizes.isValid()) {
            if (!sizes.isObject()) {
                throw std::runtime_error("Expected an object for theme sizes");
            }
            const auto readSize = [&](const std::string &key, float defaultValue) {
                const auto value = sizes[key];
                if (value.isValid() && !value.isNumber()) {
                    throw std::runtime_error("Expected a number for theme size " + key);
                }
                return value.getFloat(defaultValue);
            };
            theme.ICON_SCALE = readSize("iconScale", theme.ICON_SCALE);
            theme.ICON_STROKE_WIDTH = readSize("iconStrokeWidth", theme.ICON_STROKE_WIDTH);
        }
        if (const auto colors = document.getRoot()["gitMarkers"]; colors.isValid()) {
            if (!colors.isObject()) {
                throw std::runtime_error("Expected an object for Git marker colors");
            }
            const auto readColor = [&colors](const std::string &key, const Color &fallback) {
                const auto color = colors[key];
                if (!color.isValid()) {
                    return fallback;
                }
                if (!color.isArray() || color.getSize() != 4) {
                    throw std::runtime_error("Expected four components for Git marker color " + key);
                }
                const auto values = color.getValues();
                if (std::ranges::any_of(values, [](const JsonValue &value) { return !value.isNumber(); })) {
                    throw std::runtime_error("Expected numeric components for Git marker color " + key);
                }
                return Color{values[0].getFloat(), values[1].getFloat(), values[2].getFloat(), values[3].getFloat()};
            };
            auto &markers = theme.GIT_MARKERS;
            markers.added = readColor("added", markers.added);
            markers.modified = readColor("modified", markers.modified);
            markers.deleted = readColor("deleted", markers.deleted);
            markers.untracked = readColor("untracked", markers.untracked);
        }
        return theme;
    }
}
