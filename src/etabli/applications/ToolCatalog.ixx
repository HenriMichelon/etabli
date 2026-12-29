export module etabli.app.applications.tool_catalog;

import std;

export namespace etabli {
    enum class DesktopEntryKind { TOOL, CATEGORY };

    struct DesktopEntry {
        DesktopEntryKind kind;
        std::string id;
        std::string label;
        std::string icon;
        std::filesystem::path target;
        std::string category;
    };

    class ToolCatalog {
    public:
        ToolCatalog();

        void launch(const DesktopEntry &entry) const;

        std::span<const DesktopEntry> getEntries() const { return entries; }

        const DesktopEntry *find(
            DesktopEntryKind kind,
            std::string_view id) const;

    private:
        std::vector<DesktopEntry> entries;
    };
}
