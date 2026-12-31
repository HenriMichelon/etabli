export module etabli.language_preferences;

import std;

export namespace etabli {
    std::string loadPreferredLanguage();
    void savePreferredLanguage(const std::string &language);
}
