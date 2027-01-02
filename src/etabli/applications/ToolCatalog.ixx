/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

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
        std::vector<char> iconPng{};
        std::string description{};
    };

    inline constexpr std::string_view UTILITIES_CATEGORY_ID = "etabli.utilities";
    inline constexpr std::string_view CALENDAR_TOOL_ID = "etabli.calendar";
    inline constexpr std::string_view LOG_TOOL_ID = "etabli.log";
    inline constexpr std::string_view TERMINAL_TOOL_ID = "etabli.terminal";
    inline constexpr std::string_view SCREENSHOT_TOOL_ID = "etabli.screenshot";
    inline constexpr std::string_view LOCK_TOOL_ID = "etabli.lock";

    class ToolCatalog {
    public:
        ToolCatalog(bool includePlatformEntries = false);

        static std::vector<std::filesystem::path> getWatchDirectories();
        static std::filesystem::path getUserLauncherDirectory();

#ifdef _WIN32
        static bool canLaunchElevated(const DesktopEntry &entry);
        std::uint32_t launch(
            const DesktopEntry &entry,
            bool elevated = false) const;
#else
        std::uint32_t launch(const DesktopEntry &entry) const;
#endif
        std::vector<std::string> getWindowApplicationIds(const DesktopEntry &entry) const;

        std::span<const DesktopEntry> getEntries() const { return entries; }

        const DesktopEntry *find(
            DesktopEntryKind kind,
            std::string_view id) const;

    private:
        std::vector<DesktopEntry> entries;

        void loadPlatformEntries();
    };
}
