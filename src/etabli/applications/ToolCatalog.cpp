module etabli.app.applications.tool_catalog;

import std;
import etabli.utils;

namespace etabli {
    ToolCatalog::ToolCatalog() {
        loadPlatformEntries();
        const auto icons = getResourceDirectory() / "icons";
        entries.push_back(
            {DesktopEntryKind::CATEGORY,
             std::string{UTILITIES_CATEGORY_ID},
             "etabli_utilities",
             (icons / "etabli-folder.svg").string(),
             {},
             {}});
        entries.push_back(
            {DesktopEntryKind::TOOL,
             std::string{SCREENSHOT_TOOL_ID},
             "etabli_screenshot",
             (icons / "etabli-screenshot.svg").string(),
             {},
             std::string{UTILITIES_CATEGORY_ID}});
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
