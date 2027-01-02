module etabli.app.applications.tool_catalog;

import std;
import etabli.json;
import etabli.utils;

namespace etabli {
    ToolCatalog::ToolCatalog(const bool includePlatformEntries) {
        if (includePlatformEntries) {
            loadPlatformEntries();
        }
        const auto &resources = getResourceDirectory();
        const auto document = JsonDocument::load(resources / "etabli" / "tool-catalog.json");
        const auto catalog = document.getRoot();
        if (!catalog.isArray()) {
            throw std::runtime_error("tool-catalog.json must contain an array of entries");
        }
        for (const auto &item : catalog.getValues()) {
            const auto kind = item["kind"].getString();
            const auto id = item["id"].getString();
            const auto label = item["label"].getString();
            const auto icon = item["icon"].getString();
            const auto category = item["category"].getString();
            if ((kind != "category" && kind != "tool") || id.empty() || label.empty() || icon.empty()) {
                throw std::runtime_error("Invalid entry in tool-catalog.json");
            }
            entries.push_back({
                .kind = kind == "category" ? DesktopEntryKind::CATEGORY : DesktopEntryKind::TOOL,
                .id = id,
                .label = label,
                .icon = (resources / "icons" / icon).string(),
                .target = {},
                .category = category,
                .description = item["description"].getString(),
            });
        }
    }

    const DesktopEntry *ToolCatalog::find(
        DesktopEntryKind kind,
        std::string_view id) const {
        const auto entry = std::ranges::find_if(entries, [kind, id](const DesktopEntry &item) {
            return item.kind == kind && item.id == id;
        });
        return entry == entries.end() ? nullptr : &*entry;
    }
}
