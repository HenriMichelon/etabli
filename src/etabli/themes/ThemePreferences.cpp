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

module etabli.app.theme_preferences;

import std;
import etabli.resources.cursor_images;
import etabli.app.theme;
import etabli.common_preferences;
import etabli.log;
import etabli.ui.theme_document;
import etabli.ui.icon_theme;
import etabli.utils;

namespace etabli::theme {
    std::vector<ui::ThemeInfo> availableThemes() {
        auto themes = ui::ThemeDocument::available();
        std::erase_if(themes, [](const ui::ThemeInfo &info) {
            try {
                const Theme theme{info.id};
                return false;
            } catch (const std::exception &) {
                return true;
            }
        });
        return themes;
    }

    std::string loadPreferredTheme() {
        constexpr auto defaultTheme = "etabli3d";
        try {
            const auto id = CommonPreferences{}.getTheme();
            const Theme theme{id};
            return id;
        } catch (const std::exception &error) {
            Log::warning("Could not load Établi theme: ", error.what());
        }
        return defaultTheme;
    }

    bool savePreferredTheme(const std::string &id) {
        try {
            CommonPreferences{}.setTheme(id);
            return true;
        } catch (const std::exception &error) {
            Log::warning("Could not save Établi theme: ", error.what());
            return false;
        }
    }

    std::vector<ui::IconThemeInfo> availableIconThemes(std::string_view themeId) {
        auto themes = ui::IconTheme::available(getResourceDirectory() / "icons");
        std::erase_if(themes, [themeId](const ui::IconThemeInfo &info) {
            try {
                const Theme theme{themeId, info.id};
                return false;
            } catch (const std::exception &) {
                return true;
            }
        });
        return themes;
    }

    Theme loadPreferredAppearance() {
        const auto themeId = loadPreferredTheme();
        const CommonPreferences preferences;
        std::string cursorTheme;
        try {
            cursorTheme = preferences.getEtabliCursorTheme();
            if (!cursorTheme.empty() && !isCursorSetAvailable(cursorTheme)) {
                Log::warning("Établi cursor theme is unavailable: ", cursorTheme);
                cursorTheme.clear();
            }
        } catch (const std::exception &error) {
            Log::warning("Could not load Établi cursor theme: ", error.what());
        }
        try {
            return {themeId, preferences.getEtabliIconTheme(), cursorTheme};
        } catch (const std::exception &error) {
            Log::warning("Could not load Établi icon theme: ", error.what());
        }
        return {themeId, {}, cursorTheme};
    }

    bool savePreferredIconTheme(const std::string &id) {
        try {
            CommonPreferences{}.setEtabliIconTheme(id);
            return true;
        } catch (const std::exception &error) {
            Log::warning("Could not save Établi icon theme: ", error.what());
            return false;
        }
    }

    bool savePreferredCursorTheme(const std::string &id) {
        try {
            CommonPreferences{}.setEtabliCursorTheme(id);
            return true;
        } catch (const std::exception &error) {
            Log::warning("Could not save Établi cursor theme: ", error.what());
            return false;
        }
    }
}
