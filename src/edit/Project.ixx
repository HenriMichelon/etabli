export module etabli.edit.project;

import std;
import etabli.edit.cmake_project;
import etabli.edit.project_preferences;
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.dialog.search;
import etabli.types;

export namespace etabli::edit {
    using ProjectType = std::variant<std::shared_ptr<CMakeProject>>;

    class Project {
    public:
        Project(
            std::filesystem::path directory,
            std::shared_ptr<ProjectPreferences> preferences,
            std::vector<ProjectType> projects)
            : directory{std::move(directory)},
              preferences{std::move(preferences)},
              projects{std::move(projects)} {}

        const auto &getDirectory() const { return directory; }
        auto &getPreferences() { return *preferences; }
        const auto &getPreferences() const { return std::as_const(*preferences); }
        const auto &getProjects() const { return projects; }

        std::string getProjectLabel(const ProjectType &project) const {
            return std::visit(
                [this](const auto &instance) {
                    const auto relative = instance->getDirectory().lexically_relative(directory);
                    const auto path = relative.generic_u8string();
                    return instance->getTypeLabel() + " (" + std::string{path.begin(), path.end()} + ")";
                },
                project);
        }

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
        std::shared_ptr<ProjectPreferences> preferences;
        std::vector<ProjectType> projects;
    };
}
