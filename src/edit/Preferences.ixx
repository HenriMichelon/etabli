export module etabli.edit.preferences;

import std;
import etabli.preferences_store;

export namespace etabli::edit {
    struct DockedPanelDimensions {
        float sidebarWidth;
        float bottomHeight;
    };

    enum class SymbolCategory {
        NAMESPACE,
        TYPE,
        FUNCTION,
        VARIABLE,
        CONSTANT,
        VALUE,
        EVENT,
    };

    enum class SymbolSort {
        CODE,
        ALPHABETICAL,
    };

    struct SourceTreeSettings {
        std::set<SymbolCategory> hiddenCategories;
        bool displayDetails{true};
        SymbolSort sortOrder{SymbolSort::CODE};

        bool operator==(const SourceTreeSettings &) const = default;
    };

    class Preferences {
    public:
        std::map<
            std::string,
            std::string>
        getKeymapOverrides() const;
        bool setKeymapOverrides(
            const std::map<
                std::string,
                std::string> &overrides) const;
        std::string getEditorTheme() const;
        void setEditorTheme(const std::string &name) const;
        double getFontScale(
            const std::string &key,
            double fallback) const;
        void setFontScale(
            const std::string &key,
            double value) const;
        std::filesystem::path getLastProject() const;
        std::vector<std::string> getRecentProjects() const;
        void setLastProject(const std::filesystem::path &directory) const;
        DockedPanelDimensions getDockedPanelDimensions(DockedPanelDimensions defaults) const;
        void setSidebarWidth(float width) const;
        void setBottomPanelHeight(float height) const;
        std::map<
            std::string,
            std::vector<std::string>>
        getLanguageServerCommands() const;

        PreferencesStore getFileChooserStore() const { return store; }

        SourceTreeSettings getSourceTreeSettings() const;
        void setSourceTreeSettings(const SourceTreeSettings &settings) const;

    private:
        PreferencesStore store{"etabli-edit", "preferences.json"};

        void setDockDimension(
            const std::string &key,
            float value) const;
    };
}
