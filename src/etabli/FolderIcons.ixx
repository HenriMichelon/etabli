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

#include <unicode/unistr.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shlobj.h>
#include <windows.h>
#endif

export module etabli.app.folder_icons;

import std;
import etabli.app.storage_devices;
import etabli.json;
import etabli.locale;
import etabli.utils;

namespace etabli {
    namespace {
#ifdef _WIN32
        std::filesystem::path getKnownFolderPath(
            const KNOWNFOLDERID &id,
            DWORD flags) {
            PWSTR path{};
            const auto status = SHGetKnownFolderPath(id, flags, nullptr, &path);
            const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> folder{path, CoTaskMemFree};
            return SUCCEEDED(status) && folder ? std::filesystem::path{folder.get()} : std::filesystem::path{};
        }
#else
        std::filesystem::path getXdgFolderPath(
            const std::filesystem::path &home,
            const char *key,
            std::string_view defaultName) {
            if (home.empty()) {
                return {};
            }
            if (const auto environment = std::getenv(key); environment && *environment) {
                const std::filesystem::path path{environment};
                if (path.is_absolute()) {
                    return path;
                }
            }

            const auto config = std::getenv("XDG_CONFIG_HOME");
            const std::filesystem::path configDir{config ? config : ""};
            std::ifstream dirs{(configDir.is_absolute() ? configDir : home / ".config") / "user-dirs.dirs"};
            const auto prefix = std::string{key} + '=';
            for (std::string line; std::getline(dirs, line);) {
                if (!line.starts_with(prefix)) {
                    continue;
                }
                std::istringstream value{line.substr(prefix.size())};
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
            return home / defaultName;
        }
#endif

        bool sameFolder(
            const std::filesystem::path &left,
            const std::filesystem::path &right) {
#ifdef _WIN32
            return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_EQUAL;
#else
            return left == right;
#endif
        }

        std::filesystem::path normalizeFolder(const std::filesystem::path &path) {
            auto normalized = path.lexically_normal();
            if (normalized.has_relative_path() && normalized.filename().empty()) {
                normalized = normalized.parent_path();
            }
            return normalized.make_preferred();
        }

        std::string foldName(std::string_view name) {
            std::string result;
            icu::UnicodeString::fromUTF8(name).foldCase().toUTF8String(result);
            return result;
        }

        struct IconAssociation {
            std::string icon;
            std::string knownFolder;
            std::vector<std::string> names;
            std::vector<std::string> translations;
            std::vector<std::string> extensions;
        };

        std::vector<IconAssociation> readAssociations(
            const JsonValue &entries,
            std::string_view resource) {
            if (!entries.isArray()) {
                throw std::runtime_error("Expected an array of associations in " + std::string{resource});
            }
            std::vector<IconAssociation> associations;
            for (const auto &entry : entries.getValues()) {
                IconAssociation association{
                    .icon = entry["icon"].getString(),
                    .knownFolder = entry["knownFolder"].getString(),
                };
                if (association.icon.empty() || !entry["names"].isArray()) {
                    throw std::runtime_error("Invalid association in " + std::string{resource});
                }
                for (const auto &name : entry["names"].getValues()) {
                    association.names.push_back(foldName(name.getString()));
                }
                for (const auto &key : entry["translations"].getValues()) {
                    association.translations.push_back(key.getString());
                }
                for (const auto &extension : entry["extensions"].getValues()) {
                    association.extensions.push_back(foldName(extension.getString()));
                }
                associations.push_back(std::move(association));
            }
            return associations;
        }

        struct IconCatalog {
            std::vector<IconAssociation> folders;
            std::vector<IconAssociation> categories;
        };

        const IconCatalog &getIconCatalog() {
            static const auto catalog = [] {
                const auto document = JsonDocument::load(getResourceDirectory() / "etabli" / "folder-icons.json");
                const auto root = document.getRoot();
                return IconCatalog{
                    readAssociations(root["folders"], "folder-icons.json"),
                    readAssociations(root["categories"], "folder-icons.json"),
                };
            }();
            return catalog;
        }

        bool matchesPattern(
            std::string_view name,
            std::string_view pattern) {
            const auto firstStar = pattern.find('*');
            if (firstStar == std::string_view::npos || !name.starts_with(pattern.substr(0, firstStar))) {
                return false;
            }
            name.remove_prefix(firstStar);
            pattern.remove_prefix(firstStar + 1);

            const auto lastStar = pattern.rfind('*');
            if (lastStar == std::string_view::npos) {
                return name.ends_with(pattern);
            }
            const auto suffix = pattern.substr(lastStar + 1);
            if (!name.ends_with(suffix)) {
                return false;
            }
            name.remove_suffix(suffix.size());
            pattern = pattern.substr(0, lastStar);

            for (const auto part : pattern | std::views::split('*')) {
                const auto segment = std::string_view{part};
                const auto match = name.find(segment);
                if (match == std::string_view::npos) {
                    return false;
                }
                name.remove_prefix(match + segment.size());
            }
            return true;
        }

        const char *findExactIcon(
            std::span<const IconAssociation> associations,
            std::string_view foldedName) {
            for (const auto &association : associations) {
                if (std::ranges::contains(association.names, foldedName)) {
                    return association.icon.c_str();
                }
            }
            return nullptr;
        }

        const char *findNamedIcon(
            std::span<const IconAssociation> associations,
            std::string_view name) {
            if (name.empty()) {
                return nullptr;
            }
            const auto folded = foldName(name);
            if (const auto *icon = findExactIcon(associations, folded)) {
                return icon;
            }
            for (const auto &association : associations) {
                for (const auto &key : association.translations) {
                    if (folded == foldName(key) || folded == foldName(_T(key))) {
                        return association.icon.c_str();
                    }
                }
            }
            for (const auto &association : associations) {
                if (std::ranges::any_of(association.names, [&](std::string_view pattern) {
                        return matchesPattern(folded, pattern);
                    })) {
                    return association.icon.c_str();
                }
            }
            return nullptr;
        }

        std::string getIconFilename(const std::filesystem::path &path) {
            const auto filename = path.filename().u8string();
            return {reinterpret_cast<const char *>(filename.data()), filename.size()};
        }

        struct FolderIcon {
            std::filesystem::path path;
            const char *icon;
        };

        std::vector<FolderIcon> getFolderIcons(const std::filesystem::path &home) {
            std::vector<FolderIcon> icons;
            const auto add = [&](std::string_view id, const std::filesystem::path &path) {
                const auto &associations = getIconCatalog().folders;
                const auto association = std::ranges::find(associations, id, &IconAssociation::knownFolder);
                auto normalized = normalizeFolder(path);
                if (association != associations.end() && !normalized.empty() && !sameFolder(normalized, home)) {
                    icons.push_back({std::move(normalized), association->icon.c_str()});
                }
            };
#ifdef _WIN32
            add("desktop", getKnownFolderPath(FOLDERID_Desktop, KF_FLAG_DONT_VERIFY));
            add("documents", getKnownFolderPath(FOLDERID_Documents, KF_FLAG_DONT_VERIFY));
            add("downloads", getKnownFolderPath(FOLDERID_Downloads, KF_FLAG_DONT_VERIFY));
            add("pictures", getKnownFolderPath(FOLDERID_Pictures, KF_FLAG_DONT_VERIFY));
            add("music", getKnownFolderPath(FOLDERID_Music, KF_FLAG_DONT_VERIFY));
            add("videos", getKnownFolderPath(FOLDERID_Videos, KF_FLAG_DONT_VERIFY));
            add("templates", getKnownFolderPath(FOLDERID_Templates, KF_FLAG_DONT_VERIFY));
            add("public", getKnownFolderPath(FOLDERID_Public, KF_FLAG_DONT_VERIFY));
#else
            add("desktop", getXdgFolderPath(home, "XDG_DESKTOP_DIR", "Desktop"));
            add("documents", getXdgFolderPath(home, "XDG_DOCUMENTS_DIR", "Documents"));
            add("downloads", getXdgFolderPath(home, "XDG_DOWNLOAD_DIR", "Downloads"));
            add("pictures", getXdgFolderPath(home, "XDG_PICTURES_DIR", "Pictures"));
            add("music", getXdgFolderPath(home, "XDG_MUSIC_DIR", "Music"));
            add("videos", getXdgFolderPath(home, "XDG_VIDEOS_DIR", "Videos"));
            add("templates", getXdgFolderPath(home, "XDG_TEMPLATES_DIR", "Templates"));
            add("public", getXdgFolderPath(home, "XDG_PUBLICSHARE_DIR", "Public"));
#endif
            return icons;
        }
    }

    export const char *getCategoryFolderIcon(
        std::string_view name,
        std::string_view label) {
        const auto &categories = getIconCatalog().categories;
        if (const auto *icon = findNamedIcon(categories, name)) {
            return icon;
        }
        return findNamedIcon(categories, label);
    }

    export std::filesystem::path getDesktopFolderPath([[maybe_unused]] const std::filesystem::path &home) {
#ifdef _WIN32
        return getKnownFolderPath(FOLDERID_Desktop, 0);
#else
        return getXdgFolderPath(home, "XDG_DESKTOP_DIR", "Desktop");
#endif
    }

    export const char *getFolderIcon(const std::filesystem::path &path) {
        static const auto home = normalizeFolder(getHomeDirectory());
        static const auto icons = getFolderIcons(home);
        const auto normalized = normalizeFolder(path);
        const auto icon = std::ranges::find_if(icons, [&](const FolderIcon &entry) {
            return sameFolder(entry.path, normalized);
        });
        if (icon != icons.end()) {
            return icon->icon;
        }
        if (const auto *namedIcon = findNamedIcon(getIconCatalog().folders, getIconFilename(normalized))) {
            return namedIcon;
        }
        return "etabli-folder.svg";
    }

    export const char *getFileIcon(const std::filesystem::path &path) {
        static const auto associations = [] {
            const auto document = JsonDocument::load(getResourceDirectory() / "etabli" / "file-icons.json");
            return readAssociations(document.getRoot(), "file-icons.json");
        }();

        const auto filename = foldName(getIconFilename(path));
        if (const auto *icon = findExactIcon(associations, filename)) {
            return icon;
        }

        for (auto dot = filename.find('.', 1); dot != std::string::npos; dot = filename.find('.', dot + 1)) {
            const auto suffix = std::string_view{filename}.substr(dot);
            for (const auto &association : associations) {
                if (std::ranges::contains(association.extensions, suffix)) {
                    return association.icon.c_str();
                }
            }
        }
        return "etabli-file.svg";
    }
}
