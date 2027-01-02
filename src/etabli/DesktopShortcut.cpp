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

        std::string escapeEntry(std::string_view text) {
            std::string result;
            for (const char ch : text) {
                switch (ch) {
                case '\\':
                    result += "\\\\";
                    break;
                case '\n':
                    result += "\\n";
                    break;
                case '\r':
                    result += "\\r";
                    break;
                case '\t':
                    result += "\\t";
                    break;
                case ' ':
                    result += "\\s";
                    break;
                default:
                    result += ch;
                    break;
                }
            }
            return result;
        }

        std::string unescapeEntry(std::string_view text) {
            std::string result;
            for (std::size_t i = 0; i < text.size(); ++i) {
                auto ch = text[i];
                if (ch == '\\' && i + 1 < text.size()) {
                    switch (ch = text[++i]) {
                    case 'n':
                        ch = '\n';
                        break;
                    case 'r':
                        ch = '\r';
                        break;
                    case 't':
                        ch = '\t';
                        break;
                    case 's':
                        ch = ' ';
                        break;
                    }
                }
                result += ch;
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
        return {link.title.empty() ? link.url : link.title, link.url, "etabli-applications.svg"};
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
        if (directory.empty()) {
            throw std::filesystem::filesystem_error{
                "Desktop",
                std::make_error_code(std::errc::no_such_file_or_directory)};
        }
        std::filesystem::create_directories(directory);
        const auto filename = "Etabli-" + std::to_string(std::random_device{}());
        const auto temporary = directory / (filename + ".tmp");
        std::ofstream output;
        output.exceptions(std::ios::badbit | std::ios::failbit);
        output.open(temporary, std::ios::binary | std::ios::noreplace);
        try {
            output << "[Desktop Entry]\nType=Link\nName=" << escapeEntry(shortcut.label)
                   << "\nURL=" << escapeEntry(shortcut.url) << "\nIcon=" << escapeEntry(shortcut.icon)
                   << "\nX-Etabli-Shortcut=true\n";
            output.close();
        } catch (...) {
            output.exceptions(std::ios::goodbit);
            output.close();
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw;
        }
        auto name = shortcut.label;
        for (auto &ch : name) {
            if (static_cast<unsigned char>(ch) < 32 || std::string_view{"<>:\"/\\|?*"}.contains(ch)) {
                ch = '_';
            }
        }
#ifdef _WIN32
        auto device = name.substr(0, name.find('.'));
        std::ranges::transform(device, device.begin(), [](unsigned char ch) {
            return static_cast<char>(std::toupper(ch));
        });
        if (device == "CON" || device == "PRN" || device == "AUX" || device == "NUL" ||
            (device.size() == 4 && (device.starts_with("COM") || device.starts_with("LPT")))) {
            name.insert(0, "_");
        }
#endif
        if (name.empty() || name.size() > 200) {
            name = filename;
        }
        try {
            for (std::size_t suffix = 1;; ++suffix) {
                auto stem = suffix == 1 ? name : name + " (" + std::to_string(suffix) + ")";
                const auto target = directory /
                                    std::filesystem::path{std::u8string{stem.begin(), stem.end()} + u8".desktop"};
                const auto error = renameWithoutReplacement(temporary, target);
                if (!error) {
                    return target;
                }
                if (error != std::errc::file_exists) {
                    throw std::filesystem::filesystem_error{"Desktop shortcut", target, error};
                }
            }
        } catch (...) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw;
        }
    }

    std::optional<DesktopShortcut> loadDesktopShortcut(const std::filesystem::path &file) {
        std::ifstream input{file, std::ios::binary};
        DesktopShortcut shortcut;
        bool link = false;
        bool owned = false;
        std::string line;
        if (!std::getline(input, line) || (line != "[Desktop Entry]" && line != "[Desktop Entry]\r")) {
            return std::nullopt;
        }
        while (std::getline(input, line)) {
            if (line.ends_with('\r')) {
                line.pop_back();
            }
            if (line.starts_with('[')) {
                break;
            }
            if (line.starts_with("Name=")) {
                shortcut.label = unescapeEntry(std::string_view{line}.substr(5));
            } else if (line.starts_with("URL=")) {
                shortcut.url = unescapeEntry(std::string_view{line}.substr(4));
            } else if (line.starts_with("Icon=")) {
                shortcut.icon = unescapeEntry(std::string_view{line}.substr(5));
            } else if (line == "Type=Link") {
                link = true;
            } else if (line == "X-Etabli-Shortcut=true") {
                owned = true;
            }
        }
        if (link && owned && !shortcut.label.empty() &&
            (shortcut.url.starts_with("file://") || shortcut.url.starts_with("etabli:") || isWebUrl(shortcut.url) ||
             shortcut.url.starts_with("mailto:"))) {
            return shortcut;
        }
        return std::nullopt;
    }
}
