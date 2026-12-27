module etabli.edit.ui.theme;

import std;
import etabli.edit.sources.syntax;
import etabli.geometry_2d;
import etabli.json;

namespace etabli::edit {
    namespace {
        Color srgbToLinear(const Color &color) {
            const auto convert = [](const float component) {
                return component <= 0.04045f ? component / 12.92f : std::pow((component + 0.055f) / 1.055f, 2.4f);
            };
            return {convert(color.r), convert(color.g), convert(color.b), color.a};
        }
    }

    const Color Theme::SOURCE_EDITOR_BACKGROUND_COLOR = srgbToLinear(
        {29.0f / 255.0f, 38.0f / 255.0f, 56.0f / 255.0f, 1.0f});
    const Color Theme::SOURCE_EDITOR_GUTTER_COLOR = srgbToLinear(
        {52.0f / 255.0f, 64.0f / 255.0f, 88.0f / 255.0f, 1.0f});
    const Color Theme::SOURCE_EDITOR_TEXT_COLOR = srgbToLinear(
        {229.0f / 255.0f, 237.0f / 255.0f, 247.0f / 255.0f, 1.0f});
    const Color Theme::SOURCE_EDITOR_ERROR_COLOR = srgbToLinear({0.98f, 0.20f, 0.20f, 1.0f});
    const Color Theme::SOURCE_EDITOR_HIGHLIGHT_COLOR = srgbToLinear(
        {90.0f / 255.0f, 113.0f / 255.0f, 156.0f / 255.0f, 1.0f});

    Color Theme::sourceTokenColor(const TokenType type) {
        static const Color keyword = srgbToLinear({0.80f, 0.56f, 0.90f, 1.0f});
        static const Color typeColor = srgbToLinear({0.45f, 0.78f, 0.85f, 1.0f});
        static const Color builtin = srgbToLinear({0.45f, 0.72f, 0.95f, 1.0f});
        static const Color constant = srgbToLinear({0.95f, 0.62f, 0.42f, 1.0f});
        static const Color number = srgbToLinear({0.72f, 0.85f, 0.55f, 1.0f});
        static const Color string = srgbToLinear({0.62f, 0.82f, 0.52f, 1.0f});
        static const Color operatorColor = srgbToLinear({0.78f, 0.80f, 0.84f, 1.0f});
        static const Color function = srgbToLinear({0.95f, 0.85f, 0.50f, 1.0f});
        static const Color preprocessor = srgbToLinear({0.70f, 0.62f, 0.90f, 1.0f});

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

    Theme Theme::load() {
        Theme theme;
        const auto linearizeTerminalColors = [&theme] {
            for (auto *color :
                 {&theme.TERMINAL_BACKGROUND_COLOR,
                  &theme.TERMINAL_FOREGROUND_COLOR,
                  &theme.TERMINAL_CURSOR_COLOR,
                  &theme.TERMINAL_SELECTION_COLOR}) {
                *color = srgbToLinear(*color);
            }
        };
        std::ifstream stream{ETABLI_EDIT_THEME_PATH};
        if (!(stream >> std::ws) || stream.eof()) {
            linearizeTerminalColors();
            return theme;
        }

        const auto document = JsonDocument::parse(stream);
        if (const auto sizes = document.getRoot()["sizes"]; sizes.isValid()) {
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
            theme.TERMINAL_FONT_SCALE = readSize("terminalFontScale", theme.TERMINAL_FONT_SCALE);
            theme.ICON_SCALE = readSize("iconScale", theme.ICON_SCALE);
            theme.ICON_STROKE_WIDTH = readSize("iconStrokeWidth", theme.ICON_STROKE_WIDTH);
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
        if (const auto colors = document.getRoot()["terminal"]; colors.isValid()) {
            if (!colors.isObject()) {
                throw std::runtime_error("Expected an object for terminal colors");
            }
            theme.TERMINAL_BACKGROUND_COLOR = readColor(colors, "background", theme.TERMINAL_BACKGROUND_COLOR);
            theme.TERMINAL_FOREGROUND_COLOR = readColor(colors, "foreground", theme.TERMINAL_FOREGROUND_COLOR);
            theme.TERMINAL_CURSOR_COLOR = readColor(colors, "cursor", theme.TERMINAL_FOREGROUND_COLOR);
            theme.TERMINAL_SELECTION_COLOR = readColor(colors, "selection", theme.TERMINAL_SELECTION_COLOR);
        }
        if (const auto colors = document.getRoot()["gitMarkers"]; colors.isValid()) {
            if (!colors.isObject()) {
                throw std::runtime_error("Expected an object for Git marker colors");
            }
            auto &markers = theme.GIT_MARKERS;
            markers.added = readColor(colors, "added", markers.added);
            markers.modified = readColor(colors, "modified", markers.modified);
            markers.deleted = readColor(colors, "deleted", markers.deleted);
            markers.untracked = readColor(colors, "untracked", markers.untracked);
        }
        if (const auto colors = document.getRoot()["symbols"]; colors.isValid()) {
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
