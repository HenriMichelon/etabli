export module etabli.app.preferences;

import std;
import etabli.preferences_store;

export namespace etabli {
    class EtabliPreferences {
    public:
        std::vector<std::string> getApplicationFavorites() const;
        void setApplicationFavorites(const std::vector<std::string> &favorites) const;
        std::filesystem::path getScreenshotDirectory() const;
        void setScreenshotDirectory(const std::filesystem::path &directory) const;
        std::map<
            std::string,
            std::string>
        getShortcuts() const;
        void setShortcuts(
            const std::map<
                std::string,
                std::string> &shortcuts) const;
        std::map<
            std::string,
            bool>
        getVolumeVisibility() const;
        void setVolumeVisibility(
            const std::string &id,
            bool visible) const;
        bool getOpenOnDoubleClick() const;
        void setOpenOnDoubleClick(bool enabled) const;
        PreferencesStore getFileChooserStore() const;

    private:
        PreferencesStore store{"etabli", "preferences.json"};
    };
}
