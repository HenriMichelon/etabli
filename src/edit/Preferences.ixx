export module etabli.edit.preferences;

import std;
import etabli.preferences_store;

export namespace etabli::edit {
    class Preferences {
    public:
        std::filesystem::path getLastProject() const;
        void setLastProject(const std::filesystem::path &directory) const;

    private:
        PreferencesStore store{"etabli-edit", "preferences.json"};
    };
}
