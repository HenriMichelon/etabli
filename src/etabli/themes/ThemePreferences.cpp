module etabli.app.theme_preferences;

import std;
import etabli.app.theme;
import etabli.common_preferences;
import etabli.log;
import etabli.ui.theme_document;

namespace etabli::theme {
    std::vector<ui::ThemeInfo> availableThemes() {
        auto themes = ui::ThemeDocument::available();
        std::erase_if(themes, [](const ui::ThemeInfo &info) {
            try {
                const Theme theme{info.id};
                return false;
            } catch (const std::exception &) {
                return true;
            }
        });
        return themes;
    }

    std::string loadPreferredTheme() {
        constexpr auto defaultTheme = "etabli3d";
        try {
            const auto id = CommonPreferences{}.getTheme();
            const Theme theme{id};
            return id;
        } catch (const std::exception &error) {
            Log::warning("Could not load Établi theme: ", error.what());
        }
        return defaultTheme;
    }

    bool savePreferredTheme(const std::string &id) {
        try {
            CommonPreferences{}.setTheme(id);
            return true;
        } catch (const std::exception &error) {
            Log::warning("Could not save Établi theme: ", error.what());
            return false;
        }
    }
}
