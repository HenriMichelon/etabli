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

module etabli.edit.ui.theme;

import std;
import etabli.edit.preferences;
import etabli.ui.core;
import etabli.edit.sources.syntax;
import etabli.geometry_2d;
import etabli.json;
import etabli.ui.theme_document;
import etabli.ui.icon_theme;

namespace etabli::edit {
    namespace {
        using ui::ThemeDocument;

        ThemeDocument loadThemeDocument() {
            try {
                return ThemeDocument::load(Preferences{}.getEditorTheme());
            } catch (const std::exception &) {
                return ThemeDocument::load("default");
            }
        }

        const ThemeDocument &activeTheme() {
            static const auto document = loadThemeDocument();
            return document;
        }

        std::map<
            std::string,
            Color> &
        sourceColors() {
            static std::map<std::string, Color> colors;
            return colors;
        }

        Color sourceColor(
            const std::string &key,
            const Color &fallback) {
            auto &colors = sourceColors();
            if (const auto found = colors.find(key); found != colors.end()) {
                return found->second;
            }
            auto color = fallback;
            try {
                color = ThemeDocument::readColor(activeTheme().getRoot()["edit"]["sourceEditor"][key])
                            .value_or(fallback);
            } catch (const std::exception &) {
                color = fallback;
            }
            return colors.emplace(key, color).first->second;
        }
    }

    Color Theme::SOURCE_EDITOR_BACKGROUND_COLOR() {
        return sourceColor(
            "background",
            ThemeDocument::srgbToLinear({29.0f / 255.0f, 38.0f / 255.0f, 56.0f / 255.0f, 1.0f}));
    }
    Color Theme::SOURCE_EDITOR_GUTTER_COLOR() {
        return sourceColor(
            "gutter",
            ThemeDocument::srgbToLinear({52.0f / 255.0f, 64.0f / 255.0f, 88.0f / 255.0f, 1.0f}));
    }
    Color Theme::SOURCE_EDITOR_TEXT_COLOR() {
        return sourceColor(
            "text",
            ThemeDocument::srgbToLinear({229.0f / 255.0f, 237.0f / 255.0f, 247.0f / 255.0f, 1.0f}));
    }
    Color Theme::SOURCE_EDITOR_ERROR_COLOR() {
        return sourceColor("error", ThemeDocument::srgbToLinear({0.98f, 0.20f, 0.20f, 1.0f}));
    }
    Color Theme::SOURCE_EDITOR_HIGHLIGHT_COLOR() {
        return sourceColor(
            "highlight",
            ThemeDocument::srgbToLinear({90.0f / 255.0f, 113.0f / 255.0f, 156.0f / 255.0f, 1.0f}));
    }

    Color Theme::sourceTokenColor(const TokenType type) {
        switch (type) {
        case TokenType::KEYWORD:
            return sourceColor("keyword", ThemeDocument::srgbToLinear({0.80f, 0.56f, 0.90f, 1.0f}));
        case TokenType::TYPE:
            return sourceColor("type", ThemeDocument::srgbToLinear({0.45f, 0.78f, 0.85f, 1.0f}));
        case TokenType::BUILTIN:
            return sourceColor("builtin", ThemeDocument::srgbToLinear({0.45f, 0.72f, 0.95f, 1.0f}));
        case TokenType::CONSTANT:
            return sourceColor("constant", ThemeDocument::srgbToLinear({0.95f, 0.62f, 0.42f, 1.0f}));
        case TokenType::NUMBER:
            return sourceColor("number", ThemeDocument::srgbToLinear({0.72f, 0.85f, 0.55f, 1.0f}));
        case TokenType::STRING:
            return sourceColor("string", ThemeDocument::srgbToLinear({0.62f, 0.82f, 0.52f, 1.0f}));
        case TokenType::OPERATOR:
            return sourceColor("operator", ThemeDocument::srgbToLinear({0.78f, 0.80f, 0.84f, 1.0f}));
        case TokenType::FUNCTION:
            return sourceColor("function", ThemeDocument::srgbToLinear({0.95f, 0.85f, 0.50f, 1.0f}));
        case TokenType::PREPROCESSOR:
            return sourceColor("preprocessor", ThemeDocument::srgbToLinear({0.70f, 0.62f, 0.90f, 1.0f}));
        case TokenType::ERROR:
            return SOURCE_EDITOR_ERROR_COLOR();
        default:
            return SOURCE_EDITOR_TEXT_COLOR();
        }
    }

    Color Theme::terminalPaletteColor(const std::uint8_t index) const {
        static constexpr std::array<Color, 16> ansiColors{{
            {0.0f, 0.0f, 0.0f, 1.0f},
            {170.0f / 255.0f, 0.0f, 0.0f, 1.0f},
            {0.0f, 170.0f / 255.0f, 0.0f, 1.0f},
            {170.0f / 255.0f, 85.0f / 255.0f, 0.0f, 1.0f},
            {0.0f, 0.0f, 170.0f / 255.0f, 1.0f},
            {170.0f / 255.0f, 0.0f, 170.0f / 255.0f, 1.0f},
            {0.0f, 170.0f / 255.0f, 170.0f / 255.0f, 1.0f},
            {170.0f / 255.0f, 170.0f / 255.0f, 170.0f / 255.0f, 1.0f},
            {85.0f / 255.0f, 85.0f / 255.0f, 85.0f / 255.0f, 1.0f},
            {1.0f, 85.0f / 255.0f, 85.0f / 255.0f, 1.0f},
            {85.0f / 255.0f, 1.0f, 85.0f / 255.0f, 1.0f},
            {1.0f, 1.0f, 85.0f / 255.0f, 1.0f},
            {85.0f / 255.0f, 85.0f / 255.0f, 1.0f, 1.0f},
            {1.0f, 85.0f / 255.0f, 1.0f, 1.0f},
            {85.0f / 255.0f, 1.0f, 1.0f, 1.0f},
            {1.0f, 1.0f, 1.0f, 1.0f},
        }};
        if (index < ansiColors.size()) {
            return ThemeDocument::srgbToLinear(ansiColors[index]);
        }
        if (index < 232) {
            constexpr std::uint8_t levels[]{0, 95, 135, 175, 215, 255};
            const auto value = index - 16;
            return terminalRgbColor(levels[value / 36], levels[(value / 6) % 6], levels[value % 6]);
        }
        const auto gray = static_cast<std::uint8_t>(8 + (index - 232) * 10);
        return terminalRgbColor(gray, gray, gray);
    }

    Color Theme::terminalRgbColor(
        const std::uint8_t red,
        const std::uint8_t green,
        const std::uint8_t blue) const {
        constexpr float scale{1.0f / 255.0f};
        return ThemeDocument::srgbToLinear({red * scale, green * scale, blue * scale, 1.0f});
    }

    std::vector<ui::ThemeInfo> Theme::availableThemes() {
        auto themes = ThemeDocument::available();
        std::erase_if(themes, [](const auto &theme) { return theme.id == "default"; });
        return themes;
    }

    std::shared_ptr<ui::Style> Theme::loadUiStyle() { return activeTheme().createStyle(); }

    std::filesystem::path Theme::iconPath(const std::string &name) {
        const auto &theme = activeTheme();
        const auto &icons = theme.getIconTheme();
        const auto path = std::filesystem::path{name};
        if (path.extension() == ".png") {
            return icons->resolve(path);
        }
        const auto role = path.stem().string();
        if (role == "x") {
            return icons->resolve(theme.icon("edit", "close"));
        }
        try {
            return icons->resolve(theme.icon("edit", role));
        } catch (const std::runtime_error &) {
            return icons->resolve(name.ends_with(".svg") ? name : name + ".svg");
        }
    }

    Theme Theme::load() {
        Theme theme;
        const auto &document = activeTheme();
        const auto root = document.getRoot();
        const auto edit = root["edit"];
        theme.BAR_HEIGHT = document.size("barHeight");
        theme.COMPACT_PADDING = document.size("compactPadding");
        theme.BASE_ICON_SIZE = document.size("icon");
        theme.ICON_SCALE = document.size("iconScale");
        theme.ICON_STROKE_WIDTH = document.size("iconStrokeWidth");
        theme.INTERFACE_FONT_SCALE = static_cast<float>(Preferences{}.getFontScale("interface", document.fontScale()));
        const auto editFonts = edit["fonts"];
        theme.MAIN_PANEL_FONT_SCALE = static_cast<float>(
            Preferences{}.getFontScale("mainPanel", editFonts["mainPanelScale"].getFloat(theme.MAIN_PANEL_FONT_SCALE)));
        theme.SOURCE_FONT_SCALE = editFonts["sourceEditorScale"].getFloat(theme.SOURCE_FONT_SCALE);
        theme.TERMINAL_FONT_SCALE = static_cast<float>(
            Preferences{}.getFontScale("terminal", editFonts["terminalScale"].getFloat(theme.TERMINAL_FONT_SCALE)));
        theme.INTERFACE_SDF_THRESHOLD = document.fontSdfThreshold("interfaceSdfThreshold");
        theme.MONOSPACE_SDF_THRESHOLD = document.fontSdfThreshold("monospaceSdfThreshold");
        theme.SDF_EDGE_WIDTH = document.fontSdfThreshold("sdfEdgeWidth").value_or(theme.SDF_EDGE_WIDTH);
        if (const auto colors = root["colors"]; colors.isObject()) {
            const auto applyColor = [&](const std::string &key, Color &target) {
                target = ThemeDocument::readColor(colors[key]).value_or(target);
            };
            applyColor("textDimmed", theme.SECONDARY_TEXT_COLOR);
            applyColor("textWarning", theme.WARNING_TEXT_COLOR);
            applyColor("textError", theme.ERROR_TEXT_COLOR);
            applyColor("separator", theme.SEPARATOR_COLOR);
        }
        const auto terminalColors = edit["terminal"];
        theme.TERMINAL_BACKGROUND_COLOR = ThemeDocument::readColor(terminalColors["background"])
                                              .value_or(ThemeDocument::srgbToLinear(theme.TERMINAL_BACKGROUND_COLOR));
        theme.TERMINAL_FOREGROUND_COLOR = ThemeDocument::readColor(terminalColors["foreground"])
                                              .value_or(ThemeDocument::srgbToLinear(theme.TERMINAL_FOREGROUND_COLOR));
        theme.TERMINAL_CURSOR_COLOR = ThemeDocument::readColor(terminalColors["cursor"])
                                          .value_or(theme.TERMINAL_FOREGROUND_COLOR);
        theme.TERMINAL_SELECTION_COLOR = ThemeDocument::readColor(terminalColors["selection"])
                                             .value_or(ThemeDocument::srgbToLinear(theme.TERMINAL_SELECTION_COLOR));
        const auto readApplicationColor = [](const JsonValue &value, const Color &fallback) {
            if (!value.isValid()) {
                return fallback;
            }
            return ThemeDocument::readColor(value, false).value_or(fallback);
        };
        if (const auto colors = edit["gitMarkers"]; colors.isValid()) {
            if (!colors.isObject()) {
                throw std::runtime_error("Expected an object for Git marker colors");
            }
            const auto applyGitColors = [&](GitMarkerColors &palette) {
                palette.added = readApplicationColor(colors["added"], palette.added);
                palette.modified = readApplicationColor(colors["modified"], palette.modified);
                palette.deleted = readApplicationColor(colors["deleted"], palette.deleted);
                palette.untracked = readApplicationColor(colors["untracked"], palette.untracked);
            };
            applyGitColors(theme.GIT_MARKERS);
            applyGitColors(theme.GIT_PANEL_COLORS);
        }
        if (const auto colors = edit["symbols"]; colors.isValid()) {
            if (!colors.isObject()) {
                throw std::runtime_error("Expected an object for symbol colors");
            }
            for (auto &[key, color] : theme.SYMBOL_COLORS) {
                color = readApplicationColor(colors[key], color);
            }
        }
        return theme;
    }
}
