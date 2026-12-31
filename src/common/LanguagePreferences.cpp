module etabli.language_preferences;

import std;
import etabli.json;
import etabli.log;
import etabli.preferences_store;

namespace etabli {
    std::string loadPreferredLanguage() {
        try {
            const PreferencesStore store{"etabli", "language.json"};
            const auto document = store.load();
            const auto language = document.getRoot().getString("language", "auto");
            if (language == "en" || language == "fr") {
                return language;
            }
        } catch (const std::exception &error) {
            Log::warning("Could not load Établi language: ", error.what());
        }
        return "auto";
    }

    void savePreferredLanguage(const std::string &language) {
        const PreferencesStore store{"etabli", "language.json"};
        const auto document = store.load();
        document.getRoot().set("language", language);
        store.save(document);
    }
}
