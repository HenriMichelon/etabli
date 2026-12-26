module;
#include <nlohmann/json.hpp>

module etabli.edit.ui.theme;

import std;

namespace etabli::edit {
    Theme Theme::load() {
        Theme theme;
        std::ifstream stream{ETABLI_EDIT_THEME_PATH};
        if (!stream) {
            return theme;
        }

        const auto document = nlohmann::json::parse(stream);
        if (const auto sizes = document.find("sizes"); sizes != document.end()) {
            theme.ICON_SCALE = sizes->value("iconScale", theme.ICON_SCALE);
            theme.ICON_STROKE_WIDTH = sizes->value("iconStrokeWidth", theme.ICON_STROKE_WIDTH);
        }
        return theme;
    }
}
