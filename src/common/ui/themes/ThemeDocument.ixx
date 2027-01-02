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

export module etabli.ui.theme_document;

import std;
import etabli.geometry_2d;
import etabli.json;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.icon_theme;

export namespace etabli::ui {
    struct ThemeInfo {
        std::string id;
        std::string name;
    };

    class ThemeDocument {
    public:
        static ThemeDocument load(
            std::string_view id,
            std::string_view iconThemeId = {},
            std::string_view cursorSetId = {});
        static std::vector<ThemeInfo> available();
        JsonValue getRoot() const;
        std::shared_ptr<Style> createStyle() const;
        FloatingWindowStyle createWorkbenchWindowStyle() const;
        float size(const std::string &key) const;
        float fontScale() const;
        std::optional<float> fontSdfThreshold(const std::string &key) const;
        const std::shared_ptr<const IconTheme> &getIconTheme() const { return iconTheme; }
        std::string icon(
            const std::string &application,
            const std::string &role) const;
        static std::optional<Color> readColor(
            const JsonValue &value,
            bool convertToLinear = true);
        static Color srgbToLinear(const Color &color);
        static std::string formatColor(const Color &color);

    private:
        JsonDocument document;
        std::string cursorSet;

        std::shared_ptr<const IconTheme> iconTheme;

        ThemeDocument(
            JsonDocument document,
            std::shared_ptr<const IconTheme> iconTheme,
            std::string cursorSet);
    };
}
