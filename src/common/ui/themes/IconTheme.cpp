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

module etabli.ui.icon_theme;

import std;
import etabli.json;

namespace etabli::ui {
    namespace {
        bool isRelativeIconPath(const std::filesystem::path &path) {
            return !path.empty() && !path.has_root_path() &&
                   std::ranges::none_of(path, [](const auto &part) { return part == ".."; });
        }
    }

    IconTheme::IconTheme(
        std::filesystem::path directory,
        JsonDocument document)
        : directory{std::move(directory)},
          document{std::move(document)} {}

    IconTheme IconTheme::load(
        const std::filesystem::path &directory,
        std::string_view id) {
        if (id.empty() || !std::ranges::all_of(id, [](const char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                       c == '_';
            })) {
            throw std::runtime_error("Invalid icon theme identifier");
        }
        auto document = JsonDocument::load(directory / (std::string{id} + ".json"));
        const auto root = document.getRoot();
        const auto path = std::filesystem::u8path(root["path"].getString());
        if (!isRelativeIconPath(path) || !root["icons"].isObject()) {
            throw std::runtime_error(std::format("Invalid icon theme '{}'", id));
        }
        return {directory / path, std::move(document)};
    }

    std::vector<IconThemeInfo> IconTheme::available(const std::filesystem::path &directory) {
        std::vector<IconThemeInfo> themes;
        std::error_code error;
        for (std::filesystem::directory_iterator entry{directory, error}, end; entry != end && !error;
             entry.increment(error)) {
            const auto &path = entry->path();
            if (path.extension() != ".json") {
                continue;
            }
            const auto id = path.stem().string();
            try {
                const auto theme = load(directory, id);
                themes.push_back({id, theme.document.getRoot().getString("name", id)});
            } catch (const std::exception &) {
                continue;
            }
        }
        std::ranges::sort(themes, {}, &IconThemeInfo::id);
        return themes;
    }

    std::filesystem::path IconTheme::resolve(const std::filesystem::path &name) const {
        if (name.empty() || name.is_absolute()) {
            return name;
        }
        const auto utf8 = name.generic_u8string();
        const std::string key{utf8.begin(), utf8.end()};
        const auto file = document.getRoot()["icons"][key];
        if (!file.isValid()) {
            return directory / name;
        }
        const auto path = std::filesystem::u8path(file.getString());
        if (!isRelativeIconPath(path)) {
            throw std::runtime_error(std::format("Invalid file for icon '{}'", key));
        }
        return directory / path;
    }

    std::string IconTheme::icon(
        const std::string &application,
        const std::string &role) const {
        const auto roles = document.getRoot()["roles"];
        const auto common = roles["common"][role];
        const auto value = common.isValid() ? common : roles[application][role];
        auto name = value.getString();
        if (!name.ends_with(".svg") || name.contains('\0') || name.find_first_of("/\\:") != std::string::npos) {
            throw std::runtime_error(std::format("Invalid theme SVG for '{}'", role));
        }
        return name;
    }
}
