module;

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shellapi.h>
#include <shlobj.h>
#include <windows.h>
#endif

module etabli.app.desktop_shortcut;

import std;
import etabli.app.launcher_file;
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
        const auto icon = std::filesystem::is_directory(absolute) ? "etabli-folder.svg" : "etabli-file.svg";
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

    std::filesystem::path desktopShortcutDirectory([[maybe_unused]] const std::filesystem::path &home) {
#ifdef _WIN32
        PWSTR path{};
        const auto status = SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &path);
        const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> folder{path, CoTaskMemFree};
        if (FAILED(status) || !folder) {
            return {};
        }
        return folder.get();
#else
        if (home.empty()) {
            return {};
        }
        if (const auto environment = std::getenv("XDG_DESKTOP_DIR"); environment && *environment) {
            const std::filesystem::path directory{environment};
            if (directory.is_absolute()) {
                return directory;
            }
        }
        const auto config = std::getenv("XDG_CONFIG_HOME");
        const std::filesystem::path configDir{config ? config : ""};
        std::ifstream dirs{(configDir.is_absolute() ? configDir : home / ".config") / "user-dirs.dirs"};
        constexpr std::string_view key = "XDG_DESKTOP_DIR=";
        for (std::string line; std::getline(dirs, line);) {
            if (!line.starts_with(key)) {
                continue;
            }
            std::istringstream value{line.substr(key.size())};
            std::string directory;
            value >> std::quoted(directory);
            if (directory == "$HOME") {
                return home;
            }
            if (directory.starts_with("$HOME/")) {
                return home / directory.substr(6);
            }
            if (std::filesystem::path{directory}.is_absolute()) {
                return directory;
            }
        }
        return home / "Desktop";
#endif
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
