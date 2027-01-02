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
#include <gio/gio.h>

export module etabli.app.applications.application_icon_resolver;

import std;

namespace etabli {
    namespace {
        using Path = std::filesystem::path;
        using KeyFile = std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)>;

        constexpr std::array extensions{".png", ".svg"};
        constexpr std::int64_t iconSize = 48;

        struct IconDirectory {
            Path path;
            std::int64_t distance;
            bool matches;
        };

        KeyFile readKeyFile(const Path &path) {
            KeyFile file{g_key_file_new(), g_key_file_unref};
            if (!g_key_file_load_from_file(file.get(), path.c_str(), G_KEY_FILE_NONE, nullptr)) {
                file.reset();
            }
            return file;
        }

        std::string readString(
            GKeyFile *file,
            const char *group,
            const char *key) {
            const std::unique_ptr<char, decltype(&g_free)> value{
                g_key_file_get_string(file, group, key, nullptr),
                g_free};
            return value ? g_strstrip(value.get()) : "";
        }

        std::vector<std::string> readList(
            GKeyFile *file,
            const char *key) {
            const std::unique_ptr<char *, decltype(&g_strfreev)> values{
                g_key_file_get_string_list(file, "Icon Theme", key, nullptr, nullptr),
                g_strfreev};
            std::vector<std::string> result;
            if (values) {
                for (auto **value = values.get(); *value; ++value) {
                    const auto *name = g_strstrip(*value);
                    if (*name) {
                        result.emplace_back(name);
                    }
                }
            }
            return result;
        }

        std::int64_t readSize(
            GKeyFile *file,
            const char *group,
            const char *key,
            std::int64_t fallback) {
            GError *rawError{};
            const auto value = g_key_file_get_integer(file, group, key, &rawError);
            const std::unique_ptr<GError, decltype(&g_error_free)> error{rawError, g_error_free};
            return error || value < 0 ? fallback : value;
        }

        std::string selectedTheme() {
            const auto *desktop = g_getenv("XDG_CURRENT_DESKTOP");
            const auto config = Path{g_get_user_config_dir()};
            if (desktop && g_strrstr(desktop, "KDE")) {
                if (const auto file = readKeyFile(config / "kdeglobals")) {
                    if (auto theme = readString(file.get(), "Icons", "Theme"); !theme.empty()) {
                        return theme;
                    }
                }
                return "breeze";
            }

            const auto readDesktopSetting = [] {
                auto *source = g_settings_schema_source_get_default();
                if (!source) {
                    return std::string{};
                }
                const std::unique_ptr<GSettingsSchema, decltype(&g_settings_schema_unref)> schema{
                    g_settings_schema_source_lookup(source, "org.gnome.desktop.interface", true),
                    g_settings_schema_unref};
                if (!schema || !g_settings_schema_has_key(schema.get(), "icon-theme")) {
                    return std::string{};
                }
                const std::unique_ptr<GSettings, decltype(&g_object_unref)> settings{
                    g_settings_new_full(schema.get(), nullptr, nullptr),
                    g_object_unref};
                const std::unique_ptr<char, decltype(&g_free)> value{
                    g_settings_get_string(settings.get(), "icon-theme"),
                    g_free};
                return value ? std::string{value.get()} : std::string{};
            };
            if (desktop && g_strrstr(desktop, "GNOME")) {
                if (auto theme = readDesktopSetting(); !theme.empty()) {
                    return theme;
                }
            }
            if (const auto file = readKeyFile(config / "gtk-3.0" / "settings.ini")) {
                if (auto theme = readString(file.get(), "Settings", "gtk-icon-theme-name"); !theme.empty()) {
                    return theme;
                }
            }
            return "Adwaita";
        }

        bool isSupportedIconPath(const Path &path) {
            const auto extension = path.extension();
            return extension == ".png" || extension == ".svg";
        }

        bool isIconFile(const Path &path) {
            std::error_code error;
            return isSupportedIconPath(path) && std::filesystem::is_regular_file(path, error);
        }

        std::string findIcon(
            const Path &directory,
            const std::string &name) {
            const auto path = directory / name;
            if (isSupportedIconPath(path)) {
                return isIconFile(path) ? path.string() : std::string{};
            }
            for (const auto *extension : extensions) {
                auto candidate = path;
                candidate += extension;
                if (isIconFile(candidate)) {
                    return candidate.string();
                }
            }
            return {};
        }
    }
}

export namespace etabli {
    class ApplicationIconResolver {
    public:
        ApplicationIconResolver() {
            if (const auto *home = g_get_home_dir()) {
                roots.emplace_back(Path{home} / ".icons");
            }
            roots.emplace_back(Path{g_get_user_data_dir()} / "icons");
            for (auto directory = g_get_system_data_dirs(); *directory; ++directory) {
                roots.emplace_back(Path{*directory} / "icons");
            }

            std::set<std::string> visited{"hicolor"};
            loadTheme(selectedTheme(), visited);
            visited.erase("hicolor");
            loadTheme("hicolor", visited);

            roots.emplace_back("/usr/share/pixmaps");
        }

        std::string resolve(GIcon *icon) const {
            if (!icon) {
                return {};
            }
            if (G_IS_FILE_ICON(icon)) {
                const std::unique_ptr<char, decltype(&g_free)> filename{
                    g_file_get_path(g_file_icon_get_file(G_FILE_ICON(icon))),
                    g_free};
                return filename && isIconFile(filename.get()) ? filename.get() : "";
            }
            if (!G_IS_THEMED_ICON(icon)) {
                return {};
            }
            for (auto names = g_themed_icon_get_names(G_THEMED_ICON(icon)); *names; ++names) {
                const Path name{*names};
                if (name.is_absolute() && isIconFile(name)) {
                    return name.string();
                }
                if (name.has_parent_path() || name == "." || name == "..") {
                    continue;
                }
                for (const auto &directory : searchDirectories) {
                    if (auto filename = findIcon(directory, *names); !filename.empty()) {
                        return filename;
                    }
                }
                for (const auto &root : roots) {
                    if (auto filename = findIcon(root, *names); !filename.empty()) {
                        return filename;
                    }
                }
            }
            return {};
        }

    private:
        std::vector<Path> roots;
        std::vector<Path> searchDirectories;

        void loadTheme(
            const std::string &name,
            std::set<std::string> &visited) {
            const Path theme{name};
            if (theme.empty() || theme == "." || theme == ".." || theme.has_parent_path() ||
                !visited.insert(name).second) {
                return;
            }

            KeyFile index{nullptr, g_key_file_unref};
            std::vector<Path> themeRoots;
            for (const auto &root : roots) {
                auto path = root / theme;
                std::error_code error;
                if (!std::filesystem::is_directory(path, error)) {
                    continue;
                }
                if (!index) {
                    index = readKeyFile(path / "index.theme");
                }
                themeRoots.push_back(std::move(path));
            }
            if (!index) {
                return;
            }
            g_key_file_set_list_separator(index.get(), ',');
            auto sections = readList(index.get(), "Directories");
            sections.append_range(readList(index.get(), "ScaledDirectories"));
            std::vector<IconDirectory> directories;
            for (const auto &section : sections) {
                const Path relative{section};
                if (relative.is_absolute() || std::ranges::find(relative, Path{".."}) != relative.end()) {
                    continue;
                }
                const auto *group = section.c_str();
                const auto size = readSize(index.get(), group, "Size", 0);
                if (size == 0) {
                    continue;
                }
                const auto scale = std::max<std::int64_t>(1, readSize(index.get(), group, "Scale", 1));
                const auto type = readString(index.get(), group, "Type");
                auto minimum = size;
                auto maximum = size;
                if (type == "Scalable") {
                    minimum = readSize(index.get(), group, "MinSize", size);
                    maximum = std::max(minimum, readSize(index.get(), group, "MaxSize", size));
                } else if (type != "Fixed") {
                    const auto threshold = readSize(index.get(), group, "Threshold", 2);
                    minimum = std::max<std::int64_t>(0, size - threshold);
                    maximum = size + threshold;
                }
                const auto distance = std::max(
                    {std::int64_t{0}, minimum * scale - iconSize, iconSize - maximum * scale});
                for (const auto &root : themeRoots) {
                    auto path = root / relative;
                    std::error_code error;
                    if (std::filesystem::is_directory(path, error)) {
                        directories.push_back({std::move(path), distance, scale == 1 && distance == 0});
                    }
                }
            }
            std::ranges::stable_sort(directories, {}, [](const IconDirectory &directory) {
                return std::pair{!directory.matches, directory.distance};
            });
            for (auto &directory : directories) {
                searchDirectories.push_back(std::move(directory.path));
            }

            for (const auto &parent : readList(index.get(), "Inherits")) {
                loadTheme(parent, visited);
            }
        }
    };
}
