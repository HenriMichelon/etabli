module etabli.edit.ui.theme;

import std;
import etabli.edit.preferences;
import etabli.ui.core;
import etabli.edit.sources.syntax;
import etabli.geometry_2d;
import etabli.json;
import etabli.utils;

namespace etabli::edit {
    namespace {
        Color srgbToLinear(const Color &color) {
            const auto convert = [](const float component) {
                return component <= 0.04045f ? component / 12.92f : std::pow((component + 0.055f) / 1.055f, 2.4f);
            };
            return {convert(color.r), convert(color.g), convert(color.b), color.a};
        }
    }

    namespace {
        std::optional<JsonDocument> readThemeDocument(const std::filesystem::path &path) {
            try {
                std::ifstream stream{path};
                if (stream) {
                    auto document = JsonDocument::parse(stream);
                    if (document.getRoot().isObject() && !document.getRoot().getString("name", "").empty()) {
                        return document;
                    }
                }
            } catch (const std::exception &) {
                return std::nullopt;
            }
            return std::nullopt;
        }

        std::optional<JsonDocument> readEditorTheme() {
            const auto id = Preferences{}.getEditorTheme();
            if (id == "default") {
                return std::nullopt;
            }
            return readThemeDocument(getResourceDirectory() / "themes" / (id + ".json"));
        }

        Color sourceColor(
            const std::string &key,
            const Color &fallback) {
            static const auto document = readEditorTheme();
            if (document) {
                try {
                    const auto values = document->getRoot()["sourceEditor"][key].getValues();
                    if (values.size() == 4) {
                        return srgbToLinear(
                            {values[0].getFloat(), values[1].getFloat(), values[2].getFloat(), values[3].getFloat()});
                    }
                } catch (const std::exception &) {
                    return fallback;
                }
            }
            return fallback;
        }
    }

    const Color Theme::SOURCE_EDITOR_BACKGROUND_COLOR = sourceColor(
        "background", srgbToLinear({29.0f / 255.0f, 38.0f / 255.0f, 56.0f / 255.0f, 1.0f}));
    const Color Theme::SOURCE_EDITOR_GUTTER_COLOR = sourceColor(
        "gutter", srgbToLinear({52.0f / 255.0f, 64.0f / 255.0f, 88.0f / 255.0f, 1.0f}));
    const Color Theme::SOURCE_EDITOR_TEXT_COLOR = sourceColor(
        "text", srgbToLinear({229.0f / 255.0f, 237.0f / 255.0f, 247.0f / 255.0f, 1.0f}));
    const Color Theme::SOURCE_EDITOR_ERROR_COLOR = sourceColor("error", srgbToLinear({0.98f, 0.20f, 0.20f, 1.0f}));
    const Color Theme::SOURCE_EDITOR_HIGHLIGHT_COLOR = sourceColor(
        "highlight", srgbToLinear({90.0f / 255.0f, 113.0f / 255.0f, 156.0f / 255.0f, 1.0f}));

    Color Theme::sourceTokenColor(const TokenType type) {
        static const Color keyword = sourceColor("keyword", srgbToLinear({0.80f, 0.56f, 0.90f, 1.0f}));
        static const Color typeColor = sourceColor("type", srgbToLinear({0.45f, 0.78f, 0.85f, 1.0f}));
        static const Color builtin = sourceColor("builtin", srgbToLinear({0.45f, 0.72f, 0.95f, 1.0f}));
        static const Color constant = sourceColor("constant", srgbToLinear({0.95f, 0.62f, 0.42f, 1.0f}));
        static const Color number = sourceColor("number", srgbToLinear({0.72f, 0.85f, 0.55f, 1.0f}));
        static const Color string = sourceColor("string", srgbToLinear({0.62f, 0.82f, 0.52f, 1.0f}));
        static const Color operatorColor = sourceColor("operator", srgbToLinear({0.78f, 0.80f, 0.84f, 1.0f}));
        static const Color function = sourceColor("function", srgbToLinear({0.95f, 0.85f, 0.50f, 1.0f}));
        static const Color preprocessor = sourceColor("preprocessor", srgbToLinear({0.70f, 0.62f, 0.90f, 1.0f}));

        switch (type) {
        case TokenType::KEYWORD:
            return keyword;
        case TokenType::TYPE:
            return typeColor;
        case TokenType::BUILTIN:
            return builtin;
        case TokenType::CONSTANT:
            return constant;
        case TokenType::NUMBER:
            return number;
        case TokenType::STRING:
            return string;
        case TokenType::OPERATOR:
            return operatorColor;
        case TokenType::FUNCTION:
            return function;
        case TokenType::PREPROCESSOR:
            return preprocessor;
        case TokenType::ERROR:
            return SOURCE_EDITOR_ERROR_COLOR;
        default:
            return SOURCE_EDITOR_TEXT_COLOR;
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
            return srgbToLinear(ansiColors[index]);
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
        return srgbToLinear({red * scale, green * scale, blue * scale, 1.0f});
    }

    std::vector<ThemeInfo> Theme::availableThemes() {
        std::vector<ThemeInfo> themes;
        std::error_code error;
        for (std::filesystem::directory_iterator entry{getResourceDirectory() / "themes", error}, end;
             entry != end && !error;
             entry.increment(error)) {
            const auto &path = entry->path();
            const auto id = path.stem().string();
            std::error_code statusError;
            if (path.extension() == ".json" && id != "default" && entry->is_regular_file(statusError)) {
                if (const auto document = readThemeDocument(path)) {
                    themes.push_back({id, document->getRoot().getString("name", "")});
                }
            }
        }
        std::ranges::sort(themes, {}, &ThemeInfo::id);
        return themes;
    }

    std::shared_ptr<ui::Style> Theme::loadUiStyle() {
        const auto document = readEditorTheme();
        const auto classic = document && document->getRoot().getString("style", "") == "3D";
        auto style = ui::Style::create(classic ? "3D" : "material");
        if (document) {
            try {
                const auto colors = document->getRoot()["colors"];
                const std::array mapping{
                    std::pair{"foreground", "color_foreground_up"},
                    std::pair{"textBackground", "color_foreground_down"},
                    std::pair{"foreground", "color_button"},
                    std::pair{"background", "color_panel"},
                    std::pair{"contentBackground", "color_tree_background"},
                    std::pair{"textBackground", "color_textedit_background"},
                    std::pair{"contentBackground", "color_list_background"},
                    std::pair{"contentBackground", "color_rich_text_background"},
                    std::pair{"foreground", "color_scroll_thumb"},
                    std::pair{"background", "color_tab_bar"},
                    std::pair{"foreground", "color_tab_selected"},
                    std::pair{"foreground", "color_tab_inactive"},
                    std::pair{"highlight", "color_tab_hover"},
                    std::pair{"styleShadowDeep", "color_shadow_deep"},
                    std::pair{"text", "color_text"},
                    std::pair{"styleShadowLight", "color_shadow_bright"},
                    std::pair{"styleShadowDark", "color_shadow_dark"},
                    std::pair{"highlight", "color_highlight"},
                    std::pair{"selection", "color_selected"},
                    std::pair{"button", "color_button"},
                    std::pair{"accent", "color_primary"},
                    std::pair{"accent", "color_focus"},
                    std::pair{"onAccent", "color_on_primary"},
                    std::pair{"surface", "color_surface"},
                    std::pair{"surfaceContainer", "color_surface_container"},
                    std::pair{"outline", "color_outline"},
                    std::pair{"outlineVariant", "color_outline_variant"}};
                for (const auto &[key, option] : mapping) {
                    if (colors[key].isArray()) {
                        const auto values = colors[key].getValues();
                        if (values.size() == 4) {
                            const auto color = srgbToLinear(
                                {values[0].getFloat(),
                                 values[1].getFloat(),
                                 values[2].getFloat(),
                                 values[3].getFloat()});
                            style->setOption(option, std::format("{},{},{},{}", color.r, color.g, color.b, color.a));
                        }
                    }
                }
            } catch (const std::exception &) {
                return style;
            }
        }
        return style;
    }

    Theme Theme::load() {
        Theme theme;
        theme.MAIN_PANEL_FONT_SCALE = static_cast<float>(
            Preferences{}.getFontScale("mainPanel", theme.MAIN_PANEL_FONT_SCALE));
        theme.TERMINAL_FONT_SCALE = static_cast<float>(
            Preferences{}.getFontScale("terminal", theme.TERMINAL_FONT_SCALE));
        const auto linearizeTerminalColors = [&theme] {
            for (auto *color :
                 {&theme.TERMINAL_BACKGROUND_COLOR,
                  &theme.TERMINAL_FOREGROUND_COLOR,
                  &theme.TERMINAL_CURSOR_COLOR,
                  &theme.TERMINAL_SELECTION_COLOR}) {
                *color = srgbToLinear(*color);
            }
        };
        const auto document = readEditorTheme();
        if (!document) {
            linearizeTerminalColors();
            return theme;
        }

        const auto root = document->getRoot();
        if (const auto sizes = root["sizes"]; sizes.isValid()) {
            if (!sizes.isObject()) {
                throw std::runtime_error("Expected an object for theme sizes");
            }
            const auto readSize = [&](const std::string &key, float defaultValue) {
                const auto value = sizes[key];
                if (value.isValid() && !value.isNumber()) {
                    throw std::runtime_error("Expected a number for theme size " + key);
                }
                return value.getFloat(defaultValue);
            };
            theme.TERMINAL_FONT_SCALE = static_cast<float>(
                Preferences{}.getFontScale("terminal", readSize("terminalFontScale", theme.TERMINAL_FONT_SCALE)));
            theme.ICON_SCALE = readSize("iconScale", theme.ICON_SCALE);
            theme.ICON_STROKE_WIDTH = readSize("iconStrokeWidth", theme.ICON_STROKE_WIDTH);
        }
        if (const auto fonts = root["fonts"]; fonts.isValid()) {
            if (!fonts.isObject()) {
                throw std::runtime_error("Expected an object for theme fonts");
            }
            const auto readSdfSetting = [&](const std::string &key) -> std::optional<float> {
                const auto value = fonts[key];
                if (!value.isValid()) {
                    return std::nullopt;
                }
                if (!value.isNumber()) {
                    throw std::runtime_error("Expected a numeric SDF setting for " + key);
                }
                const auto setting = value.getFloat();
                if (!(setting > 0.0f && setting <= 1.0f)) {
                    throw std::runtime_error("Expected an SDF setting greater than 0 and at most 1 for " + key);
                }
                return setting;
            };
            theme.INTERFACE_SDF_THRESHOLD = readSdfSetting("interfaceSdfThreshold");
            theme.MONOSPACE_SDF_THRESHOLD = readSdfSetting("monospaceSdfThreshold");
            theme.SDF_EDGE_WIDTH = readSdfSetting("sdfEdgeWidth").value_or(theme.SDF_EDGE_WIDTH);
        }
        const auto readColor = [](const JsonValue &colors, const std::string &key, const Color &fallback) {
            const auto color = colors[key];
            if (!color.isValid()) {
                return fallback;
            }
            if (!color.isArray() || color.getSize() != 4) {
                throw std::runtime_error("Expected four components for theme color " + key);
            }
            const auto values = color.getValues();
            if (std::ranges::any_of(values, [](const JsonValue &value) { return !value.isNumber(); })) {
                throw std::runtime_error("Expected numeric components for theme color " + key);
            }
            return Color{values[0].getFloat(), values[1].getFloat(), values[2].getFloat(), values[3].getFloat()};
        };
        if (const auto colors = root["colors"]; colors.isObject()) {
            const auto applyColor = [&](const std::string &key, Color &target) {
                if (colors[key].isValid()) {
                    target = srgbToLinear(readColor(colors, key, target));
                }
            };
            applyColor("textDimmed", theme.SECONDARY_TEXT_COLOR);
            applyColor("textWarning", theme.WARNING_TEXT_COLOR);
            applyColor("textError", theme.ERROR_TEXT_COLOR);
            applyColor("separator", theme.SEPARATOR_COLOR);
        }
        if (const auto colors = root["terminal"]; colors.isValid()) {
            if (!colors.isObject()) {
                throw std::runtime_error("Expected an object for terminal colors");
            }
            theme.TERMINAL_BACKGROUND_COLOR = readColor(colors, "background", theme.TERMINAL_BACKGROUND_COLOR);
            theme.TERMINAL_FOREGROUND_COLOR = readColor(colors, "foreground", theme.TERMINAL_FOREGROUND_COLOR);
            theme.TERMINAL_CURSOR_COLOR = readColor(colors, "cursor", theme.TERMINAL_FOREGROUND_COLOR);
            theme.TERMINAL_SELECTION_COLOR = readColor(colors, "selection", theme.TERMINAL_SELECTION_COLOR);
        }
        if (const auto colors = root["gitMarkers"]; colors.isValid()) {
            if (!colors.isObject()) {
                throw std::runtime_error("Expected an object for Git marker colors");
            }
            const auto applyGitColors = [&](GitMarkerColors &palette) {
                palette.added = readColor(colors, "added", palette.added);
                palette.modified = readColor(colors, "modified", palette.modified);
                palette.deleted = readColor(colors, "deleted", palette.deleted);
                palette.untracked = readColor(colors, "untracked", palette.untracked);
            };
            applyGitColors(theme.GIT_MARKERS);
            applyGitColors(theme.GIT_PANEL_COLORS);
        }
        if (const auto colors = root["symbols"]; colors.isValid()) {
            if (!colors.isObject()) {
                throw std::runtime_error("Expected an object for symbol colors");
            }
            for (auto &[key, color] : theme.SYMBOL_COLORS) {
                color = readColor(colors, key, color);
            }
        }
        linearizeTerminalColors();
        return theme;
    }
}
