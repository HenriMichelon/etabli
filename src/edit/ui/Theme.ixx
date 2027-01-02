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

export module etabli.edit.ui.theme;

import std;
import etabli.ui.core;
import etabli.ui.theme_document;
import etabli.edit.sources.syntax;
import etabli.geometry_2d;

export namespace etabli::edit {
    struct GitMarkerColors {
        Color added{0.37438021f, 0.66261659f, 0.26309576f, 1.0f};
        Color modified{0.19773594f, 0.59779852f, 0.71362731f, 1.0f};
        Color deleted{0.95f, 0.32f, 0.34f, 1.0f};
        Color untracked{0.89869003f, 0.37438021f, 0.17281066f, 1.0f};
    };

    class Theme {
    public:
        static constexpr float SETTINGS_WIDTH{620.0f};
        static constexpr float SETTINGS_HEIGHT{480.0f};
        static constexpr float SETTINGS_CATEGORIES_WIDTH{180.0f};
        static constexpr float SETTINGS_FIELD_HEIGHT{30.0f};
        static constexpr float SETTINGS_LABEL_WIDTH{135.0f};
        static constexpr float SETTINGS_PADDING{8.0f};
        static std::vector<ui::ThemeInfo> availableThemes();
        static std::shared_ptr<ui::Style> loadUiStyle();
        static std::filesystem::path iconPath(const std::string &name);
        static constexpr float MAIN_TOOLBAR_HEIGHT{38.0f};
        static constexpr float MAIN_TOOLBAR_ICON_SIZE{32.0f};
        static constexpr float DEBUG_POLL_INTERVAL{0.05f};
        static constexpr float BREAKPOINT_GUTTER_COLUMNS{2.0f};
        static constexpr float BREAKPOINT_RADIUS_LINE_RATIO{0.28f};
        static constexpr float BREAKPOINT_RADIUS_GUTTER_RATIO{0.4f};
        static constexpr float TREEVIEW_DRAG_THRESHOLD{4.0f};
        static constexpr Color TREEVIEW_GIT_IGNORED_COLOR{0.55f, 0.61f, 0.69f, 1.0f};
        static constexpr Color BREAKPOINT_COLOR{0.95f, 0.32f, 0.34f, 1.0f};
        static constexpr Color EXECUTION_LINE_COLOR{0.38f, 0.32f, 0.15f, 0.55f};
        static constexpr float TOOLBAR_SELECTOR_WIDTH{192.0f};
        static constexpr float SEARCH_ROW_HEIGHT{26.0f};
        static constexpr float SEARCH_DOUBLE_CLICK_DELAY{0.4f};
        static constexpr float SEARCH_WIDTH{650.0f};
        static constexpr float SEARCH_HEIGHT{550.0f};
        static constexpr float SEARCH_NAME_WIDTH{160.0f};
        static constexpr float SEARCH_CONTAINER_WIDTH{150.0f};
        static constexpr float SOURCE_EDITOR_FONT_SCALE{0.7f};
        static constexpr const char *MARKDOWN_PREVIEW_RESOURCE{"style=FLAT"};
        static constexpr float MARKDOWN_PREVIEW_PADDING{12.0f};
        static constexpr std::array<int, 6> MARKDOWN_HEADING_SIZES{180, 155, 135, 120, 110, 100};
        static constexpr float TREEVIEW_FONT_SCALE{0.56f};
        static constexpr float LOG_FONT_SCALE{0.56f};

        static constexpr std::size_t TERMINAL_MAX_TAB_LABEL{48};
        static constexpr std::size_t TERMINAL_MIN_TAB_LABEL{3};
        static constexpr float TERMINAL_WHEEL_LINES{1.0f};
        static constexpr float TERMINAL_DIM_OPACITY{0.65f};
        static constexpr float TERMINAL_MARK_THICKNESS{0.06f};
        static constexpr float TERMINAL_MIN_CURSOR_THICKNESS{1.0f};
        static constexpr float TERMINAL_STRIKE_OFFSET{0.45f};

        std::optional<float> INTERFACE_SDF_THRESHOLD;
        std::optional<float> MONOSPACE_SDF_THRESHOLD;
        float SDF_EDGE_WIDTH{1.0f};
        float MAIN_PANEL_FONT_SCALE{TREEVIEW_FONT_SCALE};
        float TERMINAL_FONT_SCALE{0.7f};
        Color TERMINAL_BACKGROUND_COLOR{0.0f, 0.0f, 0.0f, 1.0f};
        Color TERMINAL_FOREGROUND_COLOR{0.09019608f, 0.94117647f, 0.09411765f, 1.0f};
        Color TERMINAL_CURSOR_COLOR{TERMINAL_FOREGROUND_COLOR};
        Color TERMINAL_SELECTION_COLOR{0.20f, 0.32f, 0.56f, 1.0f};

        const char *INSET_CONTAINER{"style=LOWERED"};
        float BAR_HEIGHT{30.0f};
        float BASE_ICON_SIZE{12.0f};
        float INTERFACE_FONT_SCALE{0.7f};
        float SOURCE_FONT_SCALE{SOURCE_EDITOR_FONT_SCALE};
        float COMPACT_PADDING{4.0f};
        float SECONDARY_TEXT_SCALE{0.75f};
        Color WARNING_TEXT_COLOR{1.0f, 0.75f, 0.39f, 1.0f};
        Color ERROR_TEXT_COLOR{1.0f, 0.49f, 0.49f, 1.0f};
        Color SECONDARY_TEXT_COLOR{0.55f, 0.61f, 0.69f, 1.0f};
        float SEPARATOR_WIDTH{8.0f};
        Color SEPARATOR_COLOR{0.23f, 0.27f, 0.34f, 1.0f};
        float ICON_SCALE{0.65f};
        float ICON_STROKE_WIDTH{1.5f};

        GitMarkerColors GIT_MARKERS;
        GitMarkerColors GIT_PANEL_COLORS{
            .added = {0.54f, 0.78f, 0.52f, 1.0f},
            .modified = {0.55f, 0.73f, 0.97f, 1.0f},
            .deleted = {0.95f, 0.49f, 0.49f, 1.0f},
            .untracked = {0.91f, 0.74f, 0.43f, 1.0f},
        };
        std::map<std::string, Color> SYMBOL_COLORS{
            {"namespace", {0.86f, 0.68f, 0.95f, 1.00f}},
            {"type", {0.55f, 0.85f, 0.90f, 1.00f}},
            {"function", {0.95f, 0.85f, 0.50f, 1.00f}},
            {"variable", {0.58f, 0.78f, 0.98f, 1.00f}},
            {"constant", {0.98f, 0.72f, 0.52f, 1.00f}},
            {"value", {0.72f, 0.88f, 0.58f, 1.00f}},
            {"event", {0.96f, 0.70f, 0.80f, 1.00f}},
        };

        static Color SOURCE_EDITOR_BACKGROUND_COLOR();
        static Color SOURCE_EDITOR_GUTTER_COLOR();
        static Color SOURCE_EDITOR_TEXT_COLOR();
        static Color SOURCE_EDITOR_ERROR_COLOR();
        static Color SOURCE_EDITOR_HIGHLIGHT_COLOR();

        static Color sourceTokenColor(TokenType type);
        static Theme load();
        Color terminalPaletteColor(std::uint8_t index) const;
        Color terminalRgbColor(
            std::uint8_t red,
            std::uint8_t green,
            std::uint8_t blue) const;
    };
}
