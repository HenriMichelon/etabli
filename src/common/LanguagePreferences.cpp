module etabli.language_preferences;

import std;
import etabli.common_preferences;
import etabli.log;

namespace etabli {
    std::string loadPreferredLanguage() {
        try {
            const auto language = CommonPreferences{}.getLanguage();
            if (language == "en" || language == "fr") {
                return language;
            }
        } catch (const std::exception &error) {
            Log::warning("Could not load Établi language: ", error.what());
        }
        return "auto";
    }

    void savePreferredLanguage(const std::string &language) { CommonPreferences{}.setLanguage(language); }
}
