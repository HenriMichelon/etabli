module etabli.edit.ui.theme;

import std;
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
