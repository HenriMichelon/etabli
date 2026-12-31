module etabli.app.applications.tool_catalog;

import std;
import etabli.app.session_actions;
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
        const auto addUtility = [&](std::string_view id, const char *label, const char *icon) {
            entries.push_back(
                {DesktopEntryKind::TOOL,
                 std::string{id},
                 label,
                 (icons / icon).string(),
                 {},
                 std::string{UTILITIES_CATEGORY_ID}});
        };
        addUtility(SCREENSHOT_TOOL_ID, "etabli_screenshot", "etabli-screenshot.svg");
        const auto lockAppearance = std::ranges::find(
            sessionActionAppearance,
            SessionAction::LOCK,
            &SessionActionAppearance::action);
        if (lockAppearance != sessionActionAppearance.end()) {
            addUtility(LOCK_TOOL_ID, lockAppearance->label, lockAppearance->icon);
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
