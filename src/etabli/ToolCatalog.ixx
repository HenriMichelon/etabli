export module etabli.app.tool_catalog;

import std;

export namespace etabli {
    enum class DesktopEntryKind { TOOL, CATEGORY };

    struct DesktopEntry {
        DesktopEntryKind kind;
        std::string id;
        std::string label;
        std::string icon;
        std::string executable;
        std::string category;
    };

    class ToolCatalog {
    public:
        ToolCatalog(const std::filesystem::path &path);

        std::span<const DesktopEntry> getEntries() const { return entries; }

        const DesktopEntry *find(
            DesktopEntryKind kind,
            std::string_view id) const;

    private:
        std::vector<DesktopEntry> entries;
    };
}
