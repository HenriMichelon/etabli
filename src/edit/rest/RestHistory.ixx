export module etabli.edit.rest.history;

import std;

export namespace etabli::edit {
    struct RestHistoryEntry {
        std::filesystem::path path;
        std::size_t line{};
        std::string timestamp;
        std::string method;
        std::string url;
        long status{};
    };

    std::vector<RestHistoryEntry> readRestHistory(const std::filesystem::path &root);
    void appendRestHistory(const std::vector<RestHistoryEntry> &entries);
}
