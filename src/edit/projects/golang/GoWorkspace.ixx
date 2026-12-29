export module etabli.edit.projects.golang.workspace;

import std;

export namespace etabli::edit {
    std::vector<std::filesystem::path> readGoWorkspace(const std::filesystem::path &directory);
    std::map<
        std::string,
        std::filesystem::path>
    goWorkspaceEnvironment(const std::filesystem::path &workspace);
}
