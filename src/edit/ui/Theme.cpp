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
        return theme;
    }
}
