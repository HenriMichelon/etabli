module etabli.app.applications.tool_catalog;

import std;

namespace etabli {
    const DesktopEntry *ToolCatalog::find(
        DesktopEntryKind kind,
        std::string_view id) const {
        const auto entry = std::ranges::find_if(entries, [kind, id](const DesktopEntry &item) {
            return item.kind == kind && item.id == id;
        });
        return entry == entries.end() ? nullptr : &*entry;
    }
}
