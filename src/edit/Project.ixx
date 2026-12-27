export module etabli.edit.project;

import std;
import etabli.edit.context;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.theme;
import etabli.ui.core;
import etabli.edit.project_preferences;
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.dialog.search;
import etabli.types;
import etabli.locale;

export namespace etabli::edit {
    class Project {
    public:
        Project(std::filesystem::path directory)
            : directory{std::move(directory)},
              preferences{this->directory} {}

        virtual ~Project() = default;

        virtual std::string getTypeLabel() const { return _T("project_type_directory"); }

        virtual void attachBottomTabs(
            BottomPanel &,
            Context &,
            const Theme &) {}

        virtual std::shared_ptr<ui::Widget> createToolbar(
            Context &,
            const Theme &) {
            return {};
        }

        const auto &getDirectory() const { return directory; }
        auto &getPreferences() { return preferences; }
        const auto &getPreferences() const { return preferences; }

        void search(
            SearchDialog::Kind kind,
            const std::string &query,
            const SearchProjectPreferences &options,
            const std::filesystem::path &scope,
            unique_id windowId,
            std::stop_token stop,
            const SearchDialog::Reply &reply) const;
        SearchDialog::Results symbolResults(
            const std::vector<WorkspaceSymbol> &symbols,
            const std::string &query,
            const SearchProjectPreferences &options,
            unique_id windowId) const;

    private:
        std::filesystem::path directory;
        ProjectPreferences preferences;
    };
}
