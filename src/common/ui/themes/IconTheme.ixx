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

export module etabli.ui.icon_theme;

import std;
import etabli.json;

export namespace etabli::ui {
    struct IconThemeInfo {
        std::string id;
        std::string name;
    };

    class IconTheme {
    public:
        static IconTheme load(
            const std::filesystem::path &directory,
            std::string_view id);
        static std::vector<IconThemeInfo> available(const std::filesystem::path &directory);
        std::filesystem::path resolve(const std::filesystem::path &name) const;
        std::string icon(
            const std::string &application,
            const std::string &role) const;

    private:
        std::filesystem::path directory;
        JsonDocument document;

        IconTheme(
            std::filesystem::path directory,
            JsonDocument document);
    };
}
