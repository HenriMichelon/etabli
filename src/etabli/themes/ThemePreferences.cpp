module etabli.app.theme_preferences;

import std;
import etabli.app.theme;
import etabli.json;
import etabli.log;
import etabli.preferences_store;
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
            const PreferencesStore store{"etabli", "theme.json"};
            const auto document = store.load();
            const auto id = document.getRoot().getString("theme", defaultTheme);
            const Theme theme{id};
            return id;
        } catch (const std::exception &error) {
            Log::warning("Could not load Établi theme: ", error.what());
        }
        return defaultTheme;
    }

    bool savePreferredTheme(const std::string &id) {
        try {
            const PreferencesStore store{"etabli", "theme.json"};
            const auto document = store.load();
            document.getRoot().set("theme", id);
            store.save(document);
            return true;
        } catch (const std::exception &error) {
            Log::warning("Could not save Établi theme: ", error.what());
            return false;
        }
    }
}
