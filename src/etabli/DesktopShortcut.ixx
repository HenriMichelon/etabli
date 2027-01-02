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

export module etabli.app.desktop_shortcut;

import std;
import etabli.web_link;
import etabli.app.events;
import etabli.event_manager;
import etabli.geometry_2d;

export namespace etabli {
    struct DesktopShortcut {
        std::string label;
        std::string url;
        std::string icon;
        std::string description{};
    };

    struct DesktopShortcutRequest {
        std::vector<DesktopShortcut> shortcuts;
        std::optional<Point2D> position = std::nullopt;
        std::vector<std::filesystem::path> paths{};
    };

    inline constexpr Event<DesktopShortcutRequest> CREATE_DESKTOP_SHORTCUTS{};
    inline constexpr char DEFAULT_WEB_SHORTCUT_ICON[] = "etabli-url.svg";

    DesktopShortcut makeWebShortcut(const WebLink &link);
    DesktopShortcut makePathShortcut(const std::filesystem::path &path);
    DesktopShortcut makeInternalShortcut(
        std::string label,
        std::string_view kind,
        std::string_view id,
        std::string icon);
    bool openSettingsShortcut(
        std::string_view id,
        const SettingsWindowSource &source = {});
    std::string decodeShortcutUrl(std::string_view text);
    std::filesystem::path shortcutFilePath(std::string_view url);
    std::filesystem::path desktopShortcutDirectory(const std::filesystem::path &home);
    std::filesystem::path saveDesktopShortcut(
        const std::filesystem::path &directory,
        const DesktopShortcut &shortcut);
}
