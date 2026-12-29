export module etabli.edit.projects.golang.workspace;

import std;
import etabli.process_options;

export namespace etabli::edit {
    std::vector<std::filesystem::path> readGoWorkspace(const std::filesystem::path &directory);
    ProcessEnvironment goWorkspaceEnvironment(const std::filesystem::path &workspace);
}
