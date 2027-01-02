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

module;

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shellapi.h>
#include <windows.h>
#endif

module etabli.app.desktop_shortcut;

import std;
import etabli.app.launcher_file;
import etabli.app.folder_icons;
import etabli.web_link;
import etabli.app.file_operations;
import etabli.app.events;
import etabli.context;
import etabli.event_manager;

namespace etabli {
    namespace {
        std::string encodeUrl(std::string_view text) {
            std::string result;
            constexpr std::string_view digits = "0123456789ABCDEF";
            for (const unsigned char ch : text) {
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
                    std::string_view{"-._~/"}.contains(ch)) {
                    result += ch;
                } else {
                    result += '%';
                    result += digits[ch >> 4];
                    result += digits[ch & 15];
                }
            }
            return result;
        }
    }

    bool openSettingsShortcut(
        std::string_view id,
        const SettingsWindowSource &source) {
#ifdef _WIN32
        if (id == "windows") {
            const auto result = ShellExecuteW(nullptr, L"open", L"ms-settings:", nullptr, nullptr, SW_SHOWNORMAL);
            if (reinterpret_cast<INT_PTR>(result) <= 32) {
                throw std::system_error{static_cast<int>(reinterpret_cast<INT_PTR>(result)), std::system_category()};
            }
            return true;
        }
#endif
        constexpr std::pair<std::string_view, const Event<SettingsWindowSource> *> entries[]{
            {"keymap", &OPEN_KEYMAP},
            {"desktop", &OPEN_DESKTOP_SETTINGS},
            {"application", &OPEN_ETABLI_SETTINGS},
            {"default-applications", &OPEN_DEFAULT_APPLICATIONS_SETTINGS},
            {"hardware", &OPEN_HARDWARE_SETTINGS},
            {"desktop-bar", &OPEN_DESKTOP_BAR_SETTINGS},
            {"volumes", &OPEN_VOLUMES_SETTINGS},
            {"display", &OPEN_DISPLAY_SETTINGS},
            {"lock-screen", &OPEN_LOCK_SCREEN_SETTINGS},
            {"input", &OPEN_INPUT_SETTINGS},
            {"power", &OPEN_POWER_SETTINGS},
        };
        const auto entry = std::ranges::find(entries, id, [](const auto &entry) { return entry.first; });
        if (entry == std::end(entries)) {
            return false;
        }
        ctx().events.push(*entry->second, source);
        return true;
    }

    std::string decodeShortcutUrl(std::string_view text) {
        std::string result;
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '%' && i + 2 < text.size()) {
                unsigned int byte{};
                const auto end = text.data() + i + 3;
                const auto match = std::from_chars(text.data() + i + 1, end, byte, 16);
                if (match.ec == std::errc{} && match.ptr == end && byte != 0) {
                    result += static_cast<char>(byte);
                    i += 2;
                    continue;
                }
            }
            result += text[i];
        }
        return result;
    }

    DesktopShortcut makeWebShortcut(const WebLink &link) {
        return {link.title.empty() ? link.url : link.title, link.url, DEFAULT_WEB_SHORTCUT_ICON};
    }

    DesktopShortcut makePathShortcut(const std::filesystem::path &path) {
        auto absolute = std::filesystem::absolute(path).lexically_normal();
        const auto label = fileDisplayName(absolute.filename().empty() ? absolute : absolute.filename());
        const auto utf8 = absolute.generic_u8string();
        auto encoded = encodeUrl({reinterpret_cast<const char *>(utf8.data()), utf8.size()});
        const auto icon = std::filesystem::is_directory(absolute) ? getFolderIcon(absolute) : getFileIcon(absolute);
#ifdef _WIN32
        if (encoded.size() >= 4 && encoded.substr(1, 3) == "%3A") {
            encoded.replace(1, 3, ":");
        }
        if (encoded.starts_with("//")) {
            encoded.erase(0, 2);
            return {label, "file://" + encoded, icon};
        }
#endif
        return {label, (encoded.starts_with('/') ? "file://" : "file:///") + encoded, icon};
    }

    DesktopShortcut makeInternalShortcut(
        std::string label,
        std::string_view kind,
        std::string_view id,
        std::string icon) {
        return {std::move(label), "etabli:" + std::string{kind} + "/" + encodeUrl(id), std::move(icon)};
    }

    std::filesystem::path shortcutFilePath(std::string_view url) {
        auto decoded = decodeShortcutUrl(url.substr(std::string_view{"file://"}.size()));
#ifdef _WIN32
        if (decoded.size() > 2 && decoded[0] == '/' && decoded[2] == ':') {
            decoded.erase(0, 1);
        } else if (!decoded.starts_with('/')) {
            decoded.insert(0, "//");
        }
#endif
        return std::filesystem::path{std::u8string{decoded.begin(), decoded.end()}};
    }

    std::filesystem::path desktopShortcutDirectory(const std::filesystem::path &home) {
        return getDesktopFolderPath(home);
    }

    std::filesystem::path saveDesktopShortcut(
        const std::filesystem::path &directory,
        const DesktopShortcut &shortcut) {
        return writeDesktopLauncher(
            {},
            {},
            directory,
            {.kind = LauncherKind::LINK,
             .name = shortcut.label,
             .comment = shortcut.description,
             .target = shortcut.url,
             .icon = shortcut.icon});
    }
}
