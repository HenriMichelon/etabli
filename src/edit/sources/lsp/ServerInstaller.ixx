export module etabli.edit.sources.lsp_server_installer;

import std;

export namespace etabli::edit {
    class ServerInstaller {
    public:
        static std::vector<std::string> installedCommand(
            const std::string &name,
            const std::filesystem::path &node);
        static void install(
            const std::string &name,
            const std::filesystem::path &python,
            const std::filesystem::path &go,
            const std::filesystem::path &node,
            const std::filesystem::path &npm,
            std::stop_token stop);
    };
}
