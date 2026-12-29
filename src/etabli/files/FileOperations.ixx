export module etabli.app.file_operations;

import std;

namespace etabli {
    std::error_code renameWithoutReplacement(
        const std::filesystem::path &source,
        const std::filesystem::path &target);
}

export namespace etabli {
    std::string fileDisplayName(const std::filesystem::path &path);
    void openFile(const std::filesystem::path &path);
    std::vector<std::string> listTrash(bool showHiddenFiles);
    void trashFile(const std::filesystem::path &path);
    void createFolder(
        const std::filesystem::path &directory,
        std::string_view name);
    void renameFile(
        const std::filesystem::path &source,
        std::string_view name);
    void transferFile(
        const std::filesystem::path &source,
        const std::filesystem::path &directory,
        bool move);
}
