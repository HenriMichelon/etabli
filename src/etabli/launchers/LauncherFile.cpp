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
#ifdef __linux__
#include <glib.h>
#endif

module etabli.app.launcher_file;

import std;
import etabli.app.file_operations;

namespace etabli {
    namespace {
        std::string escapeDesktopEntry(std::string_view text) {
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

        std::string unescapeDesktopEntry(std::string_view text) {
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

        struct EntryText {
            std::vector<std::string> lines;
            std::size_t start{};
            std::size_t end{};

            auto find(std::string_view key) {
                return std::find_if(lines.begin() + start, lines.begin() + end, [key](const auto &line) {
                    return line.starts_with(key) && line.size() > key.size() && line[key.size()] == '=';
                });
            }

            std::string get(std::string_view key) {
                const auto match = find(key);
                return match == lines.begin() + end
                           ? std::string{}
                           : unescapeDesktopEntry(std::string_view{*match}.substr(key.size() + 1));
            }

            std::string localizedKey(std::string_view key) {
#ifdef __linux__
                for (auto language = g_get_language_names(); *language; ++language) {
                    const auto candidate = std::format("{}[{}]", key, *language);
                    if (find(candidate) != lines.begin() + end) {
                        return candidate;
                    }
                }
#endif
                return std::string{key};
            }

            void set(
                std::string_view key,
                std::string_view value) {
                const auto match = find(key);
                auto text = std::string{key} + "=" + escapeDesktopEntry(value);
                if (match == lines.begin() + end) {
                    lines.insert(match, std::move(text));
                    ++end;
                } else {
                    *match = std::move(text);
                }
            }
        };

        EntryText readEntry(const std::filesystem::path &file) {
            if (file.empty()) {
                return {{"[Desktop Entry]"}, 1, 1};
            }
            std::ifstream input{file, std::ios::binary};
            EntryText entry;
            bool found{};
            bool finished{};
            for (std::string line; std::getline(input, line);) {
                if (line.ends_with('\r')) {
                    line.pop_back();
                }
                if (!found && (line == "[Desktop Entry]" || line == "\xef\xbb\xbf[Desktop Entry]")) {
                    found = true;
                    entry.start = entry.end = entry.lines.size() + 1;
                } else if (found && !finished) {
                    finished = line.starts_with('[');
                    if (!finished) {
                        ++entry.end;
                    }
                }
                entry.lines.push_back(std::move(line));
            }
            if (!found || input.bad()) {
                throw std::runtime_error{file.string()};
            }
            return entry;
        }

        std::u8string launcherExtension(const std::filesystem::path &file) {
            auto extension = file.extension().u8string();
#ifdef _WIN32
            std::ranges::transform(extension, extension.begin(), [](unsigned char ch) {
                return static_cast<char8_t>(std::tolower(ch));
            });
#endif
            return extension;
        }
    }

    bool isLauncherFile(const std::filesystem::path &file) {
        const auto extension = launcherExtension(file);
#ifdef _WIN32
        if (extension == u8".lnk" || extension == u8".url") {
            return true;
        }
#endif
        return extension == u8".desktop";
    }

    LauncherFields readLauncher(const std::filesystem::path &file) {
#ifdef _WIN32
        const auto extension = launcherExtension(file);
        if (extension == u8".lnk" || extension == u8".url") {
            return readWindowsShortcut(
                file,
                extension == u8".lnk" ? LauncherKind::WINDOWS_LINK : LauncherKind::INTERNET_SHORTCUT);
        }
#endif
        auto entry = readEntry(file);
        const auto type = entry.get("Type");
        if (type != "Application" && type != "Link") {
            throw std::runtime_error{file.string()};
        }
        const bool application = type == "Application";
        return {
            .kind = application ? LauncherKind::APPLICATION : LauncherKind::LINK,
            .name = entry.get(entry.localizedKey("Name")),
            .comment = entry.get(entry.localizedKey("Comment")),
            .target = entry.get(application ? "Exec" : "URL"),
            .directory = entry.get("Path"),
            .icon = entry.get("Icon"),
            .startupNotification = entry.get("StartupNotify") == "true",
            .terminal = entry.get("Terminal") == "true",
            .managed = entry.get("X-Etabli-Shortcut") == "true"};
    }

    std::filesystem::path writeDesktopLauncher(
        const std::filesystem::path &source,
        const std::filesystem::path &destination,
        const std::filesystem::path &directory,
        const LauncherFields &fields) {
        auto entry = readEntry(source);
        const bool application = fields.kind == LauncherKind::APPLICATION;
        entry.set("Type", application ? "Application" : "Link");
        entry.set(entry.localizedKey("Name"), fields.name);
        entry.set(entry.localizedKey("Comment"), fields.comment);
        entry.set("Icon", fields.icon);
        entry.set(application ? "Exec" : "URL", fields.target);
        if (application) {
            entry.set("Path", fields.directory);
            entry.set("StartupNotify", fields.startupNotification ? "true" : "false");
            entry.set("Terminal", fields.terminal ? "true" : "false");
            if (source.empty()) {
                entry.set("X-Etabli-Launcher", "true");
            }
        } else if (source.empty() || fields.managed) {
            entry.set("X-Etabli-Shortcut", "true");
        }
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
            for (const auto &line : entry.lines) {
                output << line << '\n';
            }
            output.close();
        } catch (...) {
            output.exceptions(std::ios::goodbit);
            if (output.is_open()) {
                output.close();
            }
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw;
        }
        auto name = application ? filename + "-" + fields.name : fields.name;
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
            if (!destination.empty()) {
#ifndef _WIN32
                const auto mode = std::filesystem::status(source).permissions();
                std::filesystem::permissions(temporary, mode);
#endif
                std::filesystem::rename(temporary, destination);
                return destination;
            }
            for (std::size_t suffix = 1;; ++suffix) {
                auto stem = suffix == 1 ? name : name + " (" + std::to_string(suffix) + ")";
                const auto target = directory /
                                    std::filesystem::path{std::u8string{stem.begin(), stem.end()} + u8".desktop"};
                const auto error = renameWithoutReplacement(temporary, target);
                if (!error) {
                    return target;
                }
                if (error != std::errc::file_exists) {
                    throw std::filesystem::filesystem_error{"Launcher", target, error};
                }
            }
        } catch (...) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw;
        }
    }
}
