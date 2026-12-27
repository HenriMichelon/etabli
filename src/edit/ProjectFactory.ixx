export module etabli.edit.project_factory;

import std;
import etabli.edit.project;

export namespace etabli::edit {
    class ProjectFactory {
    public:
        static std::shared_ptr<Project> create(const std::filesystem::path &directory);
    };
}
