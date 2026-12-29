export module etabli.workbench.tool_catalog;

import std;

export namespace etabli::workbench {
    enum class DesktopEntryKind { TOOL, CATEGORY };

    struct DesktopEntry {
        DesktopEntryKind kind;
        std::string_view id;
        const char *label;
        const char *icon;
        const char *executable{};
        std::string_view category{};
    };

    inline constexpr std::array DESKTOP_ENTRIES{
        DesktopEntry{DesktopEntryKind::TOOL, "edit", "workbench_edit", "workbench-edit.svg", "edit", "development"},
        DesktopEntry{DesktopEntryKind::CATEGORY, "development", "workbench_development", "workbench-development.svg"},
    };
}
