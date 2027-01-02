export module etabli.common_preferences;

import std;
import etabli.preferences_store;

export namespace etabli {
    class CommonPreferences {
    public:
        std::string getLanguage() const;
        void setLanguage(const std::string &language) const;
        std::string getTheme() const;
        void setTheme(const std::string &theme) const;
        std::string getEtabliIconTheme() const;
        void setEtabliIconTheme(const std::string &theme) const;
        std::string getEtabliCursorTheme() const;
        void setEtabliCursorTheme(const std::string &theme) const;
        std::filesystem::path getPath() const;

    private:
        PreferencesStore store{"etabli", "common.json"};
    };
}
