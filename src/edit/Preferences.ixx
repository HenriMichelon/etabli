export module etabli.edit.preferences;

import std;
import etabli.preferences_store;

export namespace etabli::edit {
    struct DockedPanelDimensions {
        float sidebarWidth;
        float bottomHeight;
    };

    class Preferences {
    public:
        std::filesystem::path getLastProject() const;
        void setLastProject(const std::filesystem::path &directory) const;
        DockedPanelDimensions getDockedPanelDimensions(DockedPanelDimensions defaults) const;
        void setSidebarWidth(float width) const;
        void setBottomPanelHeight(float height) const;
        std::map<std::string,
                 std::vector<std::string>>
        getLanguageServerCommands() const;

    private:
        PreferencesStore store{"etabli-edit", "preferences.json"};

        void setDockDimension(const std::string &key,
                              float value) const;
    };
}
