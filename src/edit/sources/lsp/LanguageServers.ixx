export module etabli.edit.sources.lsp_servers;

import std;
import etabli.edit.sources.lsp_client;
import etabli.edit.sources.lsp_types;
import etabli.event_subscriptions;

export namespace etabli::edit {
    class LanguageServers {
    public:
        LanguageServers();
        void configure(std::map<std::string,
                                std::vector<std::string>> commands);
        std::shared_ptr<LanguageClient> forFile(const std::filesystem::path &root,
                                                const std::filesystem::path &path);

    private:
        std::map<std::string, std::vector<std::string>> commands;
        std::map<std::pair<std::filesystem::path, std::string>, std::shared_ptr<LanguageClient>> clients;
        EventSubscriptions subscriptions;
    };
}
