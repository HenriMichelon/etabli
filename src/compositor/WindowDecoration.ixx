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

#include <cairo.h>
#include <json-c/json.h>
#include <librsvg/rsvg.h>
#include <pango/pangocairo.h>

export module etabli.compositor.window_decoration;

import std;
import etabli.locale;
import etabli.common_preferences;
import etabli.resources.cursor_images;
import etabli.window_event;
import etabli.ui.icon_theme;
import etabli.window_decoration_metrics;

namespace {
    using Color = std::array<double, 4>;
    using Json = std::unique_ptr<json_object, decltype(&json_object_put)>;

    json_object *field(
        json_object *object,
        const char *name) {
        return json_object_object_get(object, name);
    }

    int length(
        json_object *value,
        int fallback) {
        return value ? std::clamp(json_object_get_int(value), 1, 128) : fallback;
    }

    Color color(
        json_object *value,
        Color fallback) {
        if (json_object_is_type(value, json_type_array) && json_object_array_length(value) == 4) {
            for (std::size_t channel = 0; channel < fallback.size(); ++channel) {
                fallback[channel] = json_object_get_double(json_object_array_get_idx(value, channel));
            }
        }
        return fallback;
    }

    json_object *item(
        json_object *array,
        std::size_t index) {
        return json_object_is_type(array, json_type_array) ? json_object_array_get_idx(array, index) : nullptr;
    }

    struct Appearance {
        Color title{0.357491, 0.565728, 0.728732, 1};
        Color button{0.634253, 0.473121, 0.303532, 1};
        Color light{0.820980, 0.886004, 0.940525, 1};
        Color dark{0.123158, 0.199663, 0.297485, 1};
        Color text{0.982207, 0.982207, 0.959347, 1};
        Color outline{0.380392, 0.450980, 0.588235, 1};
        Color outlineVariant{0.113725, 0.149020, 0.219608, 1};
        bool material = false;
        Color inactive{0.767376, 0.826657, 0.886004, 1};
        etabli::WindowDecorationMetrics<int> metrics;
        bool resizeBarRaised = true;
        std::string resizeIcon = "etabli-resize.svg";
        int height = 27;
        double iconStroke = 1.5;
        double fontScale = 0.7;
        std::shared_ptr<const etabli::ui::IconTheme> icons;
        std::string closeIcon = "x.svg";
    };

    Appearance loadAppearance(
        json_object *theme,
        const std::filesystem::path &root,
        std::string_view preferredIconTheme) {
        Appearance appearance;
        const auto *configuredIconTheme = json_object_get_string(field(theme, "iconTheme"));
        for (const auto candidate : {
                 preferredIconTheme,
                 std::string_view{configuredIconTheme ? configuredIconTheme : "etabli"},
                 std::string_view{"etabli"},
             }) {
            if (candidate.empty()) {
                continue;
            }
            try {
                auto icons = std::make_shared<const etabli::ui::IconTheme>(
                    etabli::ui::IconTheme::load(root / "icons", candidate));
                auto resizeIcon = icons->icon("etabli", "categoryGripIcon");
                auto closeIcon = icons->icon("etabli", "close");
                appearance.icons = std::move(icons);
                appearance.resizeIcon = std::move(resizeIcon);
                appearance.closeIcon = std::move(closeIcon);
                break;
            } catch (const std::exception &) {
                continue;
            }
        }
        if (!theme) {
            return appearance;
        }
        if (const auto *name = json_object_get_string(field(theme, "style"))) {
            appearance.material = std::string_view{name} == "material";
        }
        auto *colors = field(theme, "colors");
        auto *desktop = field(theme, "etabli");
        auto *layout = field(desktop, "layout");
        appearance.title = color(field(colors, "foreground"), appearance.title);
        appearance.button = color(field(colors, "button"), appearance.title);
        appearance.light = color(field(colors, "styleShadowLight"), appearance.light);
        appearance.dark = color(field(colors, "styleShadowDark"), appearance.dark);
        appearance.outline = color(field(colors, "outline"), appearance.outline);
        appearance.outlineVariant = color(field(colors, "outlineVariant"), appearance.outlineVariant);
        appearance.text = color(field(colors, "text"), appearance.text);
        appearance.inactive = color(field(field(desktop, "colors"), "inactiveTitleText"), appearance.text);
        appearance.height = length(field(layout, "categoryTitleHeight"), appearance.height);
        appearance.metrics.padding = length(field(layout, "categoryTitlePadding"), appearance.metrics.padding);
        appearance.metrics.resizeBarHeight = length(
            field(layout, "categoryGripHeight"),
            appearance.metrics.resizeBarHeight);
        auto *resizeIconSize = field(layout, "categoryGripIconSize");
        appearance.metrics.resizeIconSize = length(item(resizeIconSize, 1), appearance.metrics.resizeIconSize);
        if (const auto *relief = json_object_get_string(field(field(desktop, "chrome"), "categoryGrip"))) {
            appearance.resizeBarRaised = std::string_view{relief} == "RAISED";
        }
        auto *button = field(layout, "categoryCloseButtonSize");
        auto *icon = field(layout, "categoryCloseIconSize");
        appearance.metrics.titleButtonSize = length(item(button, 1), appearance.metrics.titleButtonSize);
        appearance.metrics.titleIconSize = length(item(icon, 1), appearance.metrics.titleIconSize);
        if (auto *stroke = field(field(theme, "sizes"), "iconStrokeWidth")) {
            appearance.iconStroke = json_object_get_double(stroke);
        }
        if (auto *scale = field(field(theme, "fonts"), "interfaceScale")) {
            appearance.fontScale = json_object_get_double(scale);
        }
        return appearance;
    }

    struct AppearanceState {
        std::filesystem::path root;
        std::filesystem::path preferencePath;
        std::optional<std::string> preferenceSource;
        std::optional<std::string> themeSource;
        std::string themeName = "etabli3d";
        std::string iconThemeName;
        std::string cursorThemeOverride;
        std::string cursorThemeName;
        Appearance value;
    };

    std::optional<std::string> readFile(const std::filesystem::path &path) {
        if (path.empty()) {
            return std::nullopt;
        }
        std::ifstream input{path, std::ios::binary};
        if (!input) {
            return std::nullopt;
        }
        return std::string{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    }

    bool refreshAppearance(AppearanceState &state) {
        bool iconThemeChanged{};
        bool cursorThemeChanged{};
        if (auto source = readFile(state.preferencePath); source != state.preferenceSource) {
            state.preferenceSource = std::move(source);
            try {
                const etabli::CommonPreferences preferences;
                const auto name = preferences.getTheme();
                auto cursorTheme = preferences.getEtabliCursorTheme();
                if (!cursorTheme.empty() && !etabli::isCursorSetAvailable(cursorTheme)) {
                    cursorTheme.clear();
                }
                cursorThemeChanged = cursorTheme != state.cursorThemeOverride;
                state.cursorThemeOverride = std::move(cursorTheme);
                auto iconTheme = preferences.getEtabliIconTheme();
                iconThemeChanged = iconTheme != state.iconThemeName;
                state.iconThemeName = std::move(iconTheme);
                const bool valid = !name.empty() && std::ranges::all_of(name, [](char character) {
                    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                           (character >= '0' && character <= '9') || character == '-' || character == '_';
                });
                state.themeName = valid ? name : "etabli3d";
            } catch (const std::exception &) {
                state.themeName = "etabli3d";
                iconThemeChanged = !state.iconThemeName.empty();
                state.iconThemeName.clear();
                cursorThemeChanged = !state.cursorThemeOverride.empty();
                state.cursorThemeOverride.clear();
            }
        }
        auto source = readFile(state.root / "themes" / (state.themeName + ".json"));
        if (!source && state.themeName != "etabli3d") {
            source = readFile(state.root / "themes/etabli3d.json");
        }
        if (source == state.themeSource && !iconThemeChanged && !cursorThemeChanged) {
            return false;
        }
        state.themeSource = std::move(source);
        Json theme{state.themeSource ? json_tokener_parse(state.themeSource->c_str()) : nullptr, json_object_put};
        if (state.themeSource && !json_object_is_type(theme.get(), json_type_object)) {
            return false;
        }
        const auto *cursorSet = json_object_get_string(field(theme.get(), "cursorSet"));
        state.cursorThemeName = state.cursorThemeOverride.empty() ? (cursorSet ? cursorSet : "")
                                                                  : state.cursorThemeOverride;
        state.value = loadAppearance(theme.get(), state.root, state.iconThemeName);
        return true;
    }

    AppearanceState &appearanceState() {
        static auto state = [] {
            AppearanceState value;
            std::error_code error;
            value.root = std::filesystem::read_symlink("/proc/self/exe", error).parent_path();
            if (value.root.filename() == "bin") {
                value.root = value.root.parent_path();
            }
            value.preferencePath = etabli::CommonPreferences{}.getPath();
            if (!refreshAppearance(value)) {
                const auto fallback = readFile(value.root / "themes/etabli3d.json");
                Json theme{fallback ? json_tokener_parse(fallback->c_str()) : nullptr, json_object_put};
                value.value = loadAppearance(
                    json_object_is_type(theme.get(), json_type_object) ? theme.get() : nullptr,
                    value.root,
                    value.iconThemeName);
            }
            return value;
        }();
        return state;
    }

    const Appearance &appearance() { return appearanceState().value; }

    void fill(
        cairo_t *context,
        int x,
        int y,
        int width,
        int height,
        const Color &color) {
        cairo_set_source_rgba(context, color[0], color[1], color[2], color[3]);
        cairo_rectangle(context, x, y, width, height);
        cairo_fill(context);
    }

    void raised(
        cairo_t *context,
        int x,
        int y,
        int width,
        int height,
        const Color &color) {
        const auto &style = appearance();
        fill(context, x, y, width, height, color);
        fill(context, x, y, width, 1, style.light);
        fill(context, x, y + 1, 1, height - 2, style.light);
        fill(context, x + width - 1, y + 1, 1, height - 2, style.dark);
        fill(context, x, y + height - 1, width, 1, style.dark);
    }

    int buttonX(
        int width,
        int action,
        int buttonWidth) {
        const auto &style = appearance();
        if (action == 1) {
            return style.metrics.titleMargin();
        }
        const int positionFromRight = action >= 4 ? 9 - action : action - 1;
        return style.metrics.rightTitleButtonX(width, positionFromRight, buttonWidth);
    }

    int titleButtonWidth(
        int width,
        bool hasActions) {
        const auto &style = appearance();
        return style.metrics.titleButtonExtent(width, hasActions ? 5 : 2);
    }

    void drawIcon(
        cairo_t *context,
        const char *icon,
        const RsvgRectangle &viewport,
        bool themeStroke = true) {
        const auto &style = appearance();
        if (!style.icons) {
            return;
        }
        std::filesystem::path path;
        try {
            path = style.icons->resolve(icon);
        } catch (const std::exception &) {
            return;
        }
        auto *svg = rsvg_handle_new_from_file(path.c_str(), nullptr);
        if (!svg) {
            return;
        }
        const auto css = std::format(
            "svg {{color:rgb({}%,{}%,{}%);{}}}",
            style.text[0] * 100,
            style.text[1] * 100,
            style.text[2] * 100,
            themeStroke ? std::format("stroke-width:{} !important", style.iconStroke) : "");
        rsvg_handle_set_stylesheet(svg, reinterpret_cast<const guint8 *>(css.data()), css.size(), nullptr);
        rsvg_handle_render_document(svg, context, &viewport, nullptr);
        g_object_unref(svg);
    }

    void drawButtonBackground(
        cairo_t *context,
        int x,
        int y,
        int width,
        int height) {
        const auto &style = appearance();
        if (style.material) {
            const double radius = std::min(height, width) / 2.0;
            const double centerY = y + height / 2.0;
            cairo_new_sub_path(context);
            cairo_arc(context, x + width - radius, centerY, radius, -std::numbers::pi / 2, std::numbers::pi / 2);
            cairo_arc(context, x + radius, centerY, radius, std::numbers::pi / 2, 3 * std::numbers::pi / 2);
            cairo_close_path(context);
            cairo_set_source_rgba(context, style.button[0], style.button[1], style.button[2], style.button[3]);
            cairo_fill(context);
        } else {
            raised(context, x, y, width, height, style.button);
        }
    }

    void drawButton(
        cairo_t *context,
        int width,
        int action,
        int buttonWidth,
        const char *icon) {
        const auto &style = appearance();
        const int x = buttonX(width, action, buttonWidth);
        const int y = style.metrics.titleButtonTop(style.height, buttonWidth);
        drawButtonBackground(context, x, y, buttonWidth, buttonWidth);
        const RsvgRectangle viewport{
            x + (buttonWidth - style.metrics.titleIconSize) / 2.0,
            y + (buttonWidth - style.metrics.titleIconSize) / 2.0,
            static_cast<double>(style.metrics.titleIconSize),
            static_cast<double>(style.metrics.titleIconSize)};
        cairo_save(context);
        cairo_rectangle(context, x, y, buttonWidth, buttonWidth);
        cairo_clip(context);
        drawIcon(context, icon, viewport);
        cairo_restore(context);
    }

    int resizeBarProcessButtonWidth() {
        const auto &style = appearance();
        return std::min(style.metrics.titleButtonSize, style.metrics.resizeBarHeight);
    }

    bool hasResizeBarProcessButtons(
        int width,
        bool resizable,
        bool canKill) {
        const auto &style = appearance();
        const int gripWidth = resizable ? style.metrics.resizeGripSize() : 0;
        return canKill && width - gripWidth >= 2 * resizeBarProcessButtonWidth() + 2 * style.metrics.padding;
    }

    void drawResizeBarProcessButton(
        cairo_t *context,
        int x,
        const char *icon) {
        const auto &style = appearance();
        const int width = resizeBarProcessButtonWidth();
        const int y = (style.metrics.resizeBarHeight - width) / 2;
        const int iconSize = std::min(width, style.metrics.titleIconSize);
        drawButtonBackground(context, x, y, width, width);
        drawIcon(
            context,
            icon,
            RsvgRectangle{
                x + (width - iconSize) / 2.0,
                y + (width - iconSize) / 2.0,
                static_cast<double>(iconSize),
                static_cast<double>(iconSize)},
            false);
    }

    std::string formatMemory(unsigned long long bytes) {
        constexpr std::array units{"B", "KiB", "MiB", "GiB", "TiB", "PiB", "EiB"};
        double size = static_cast<double>(bytes);
        std::size_t unit = 0;
        while (size >= 1024 && unit + 1 < units.size()) {
            size /= 1024;
            ++unit;
        }
        return std::format("{:.{}f} {}", size, unit == 0 ? 0 : 1, units[unit]);
    }
}

extern "C" bool etabli_reload_decoration_theme() { return refreshAppearance(appearanceState()); }

extern "C" const std::uint32_t *etabli_decoration_cursor(
    int shape,
    int *size,
    int *hotX,
    int *hotY) {
    constexpr std::array shapes{
        etabli::MouseCursor::arrow,
        etabli::MouseCursor::resizeHorizontal,
        etabli::MouseCursor::resizeVertical,
        etabli::MouseCursor::resizeDiagonalNWSE,
    };
    try {
        const auto image = etabli::getCursorImage(
            appearanceState().cursorThemeName,
            shapes.at(shape),
            etabli::getLinuxCursorSize());
        if (image) {
            *size = image->size;
            *hotX = image->hotX;
            *hotY = image->hotY;
            return image->pixels.data();
        }
    } catch (const std::exception &) {
        return nullptr;
    }
    return nullptr;
}

extern "C" int etabli_resize_bar_height() { return appearance().metrics.resizeBarHeight; }

extern "C" int etabli_resize_grip_width() { return appearance().metrics.resizeGripSize(); }

extern "C" int etabli_resize_bar_process_action(
    int width,
    bool resizable,
    bool canKill,
    bool confirming,
    double x) {
    if (!hasResizeBarProcessButtons(width, resizable, canKill) || x < 0) {
        return 0;
    }
    const int buttonWidth = resizeBarProcessButtonWidth();
    if (x < buttonWidth) {
        return confirming ? 3 : 1;
    }
    return confirming && x < 2 * buttonWidth ? 2 : 0;
}

extern "C" void etabli_draw_resize_bar(
    unsigned char *pixels,
    int width,
    bool resizable,
    bool showStats,
    bool canKill,
    bool confirming,
    long pid,
    bool statsAvailable,
    unsigned long long virtualBytes,
    unsigned long long residentBytes,
    bool sharedAvailable,
    unsigned long long sharedBytes,
    double cpuPercent,
    unsigned long long cpuSeconds,
    const char *summary) {
    const auto &style = appearance();
    const int height = style.metrics.resizeBarHeight;
    auto *surface = cairo_image_surface_create_for_data(pixels, CAIRO_FORMAT_ARGB32, width, height, width * 4);
    auto *context = cairo_create(surface);
    if (style.resizeBarRaised) {
        raised(context, 0, 0, width, height, style.title);
    } else {
        fill(context, 0, 0, width, height, style.title);
    }
    const int gripWidth = resizable ? std::min(width, style.metrics.resizeGripSize()) : 0;
    if (resizable) {
        drawButtonBackground(context, width - gripWidth, height - gripWidth, gripWidth, gripWidth);
        const RsvgRectangle viewport{
            width - (gripWidth + style.metrics.resizeIconSize) / 2.0,
            (height - style.metrics.resizeIconSize) / 2.0,
            static_cast<double>(style.metrics.resizeIconSize),
            static_cast<double>(style.metrics.resizeIconSize)};
        drawIcon(context, style.resizeIcon.c_str(), viewport);
    }
    int start = style.metrics.padding;
    if (hasResizeBarProcessButtons(width, resizable, canKill)) {
        const int buttonWidth = resizeBarProcessButtonWidth();
        drawResizeBarProcessButton(context, 0, confirming ? "x.svg" : "etabli-force-stop.svg");
        start += buttonWidth;
        if (confirming) {
            drawResizeBarProcessButton(context, buttonWidth, "etabli-confirm.svg");
            start += buttonWidth;
        }
    }
    const int available = width - gripWidth - start - style.metrics.padding;
    if ((showStats || summary) && available > 0) {
        std::string text;
        if (confirming) {
            text = std::vformat(etabli::_T("etabli_process_force_stop_confirmation"), std::make_format_args(pid));
        } else if (summary) {
            text = summary;
        } else {
            const auto processId = pid > 0 ? std::to_string(pid) : "-";
            // const auto virtualMemory = statsAvailable ? formatMemory(virtualBytes) : "-";
            const auto residentMemory = statsAvailable ? formatMemory(residentBytes) : "-";
            // const auto sharedMemory = sharedAvailable ? formatMemory(sharedBytes) : "-";
            const auto percent = statsAvailable && cpuPercent >= 0 ? std::format("{:.1f} %", cpuPercent) : "-";
            const auto cpuTime = statsAvailable ? std::format(
                                                      "{:02}:{:02}:{:02}",
                                                      cpuSeconds / 3600,
                                                      cpuSeconds / 60 % 60,
                                                      cpuSeconds % 60)
                                                : "-";
            text = std::vformat(
                etabli::_T("etabli_process_statistics"),
                std::make_format_args(processId, residentMemory, percent, cpuTime));
        }
        auto *layout = pango_cairo_create_layout(context);
        auto *font = pango_font_description_new();
        pango_font_description_set_family(font, "Sans");
        pango_font_description_set_absolute_size(font, style.fontScale * std::min(height, 18) * PANGO_SCALE);
        pango_layout_set_font_description(layout, font);
        pango_layout_set_text(layout, text.c_str(), -1);
        pango_layout_set_width(layout, available * PANGO_SCALE);
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        pango_layout_set_single_paragraph_mode(layout, true);
        int textHeight;
        pango_layout_get_pixel_size(layout, nullptr, &textHeight);
        cairo_set_source_rgba(context, style.text[0], style.text[1], style.text[2], style.text[3]);
        cairo_move_to(context, start, (height - textHeight) / 2);
        pango_cairo_show_layout(context, layout);
        pango_font_description_free(font);
        g_object_unref(layout);
    }
    cairo_destroy(context);
    cairo_surface_flush(surface);
    cairo_surface_destroy(surface);
}

extern "C" int etabli_decoration_height() { return appearance().height; }

extern "C" void etabli_decoration_border(
    bool light,
    float *rgba) {
    const auto &style = appearance();
    const auto &color = style.material ? style.outline : (light ? style.light : style.dark);
    std::ranges::copy(color, rgba);
}

extern "C" int etabli_decoration_button_x(
    int width,
    int action) {
    return buttonX(width, action, titleButtonWidth(width, true));
}

extern "C" int etabli_decoration_action(
    int width,
    double x,
    double y,
    bool hasActions) {
    const auto &style = appearance();
    const int buttonWidth = titleButtonWidth(width, hasActions);
    const int top = style.metrics.titleButtonTop(style.height, buttonWidth);
    if (y >= top && y < top + buttonWidth) {
        for (int action = 1; action <= (hasActions ? 6 : 3); ++action) {
            const int left = buttonX(width, action, buttonWidth);
            if (x >= left && x < left + buttonWidth) {
                return action;
            }
        }
    }
    return 0;
}

extern "C" void etabli_draw_decoration(
    unsigned char *pixels,
    int width,
    const char *title,
    bool active,
    bool maximized,
    bool hasActions,
    bool listView) {
    const auto &style = appearance();
    const int buttonWidth = titleButtonWidth(width, hasActions);
    auto *surface = cairo_image_surface_create_for_data(pixels, CAIRO_FORMAT_ARGB32, width, style.height, width * 4);
    auto *context = cairo_create(surface);
    if (style.material) {
        fill(context, 0, 0, width, style.height, style.title);
        fill(context, 0, style.height - 1, width, 1, style.outlineVariant);
    } else {
        raised(context, 0, 0, width, style.height, style.title);
    }
    drawButton(context, width, 3, buttonWidth, "etabli-minimize.svg");
    drawButton(context, width, 2, buttonWidth, maximized ? "etabli-restore.svg" : "etabli-maximize.svg");
    drawButton(context, width, 1, buttonWidth, style.closeIcon.c_str());

    if (hasActions) {
        drawButton(context, width, 4, buttonWidth, "window-preferences.svg");
        drawButton(context, width, 5, buttonWidth, "zoom.svg");
        drawButton(context, width, 6, buttonWidth, listView ? "view-icons.svg" : "view-list.svg");
    }
    const int start = style.metrics.titleTextX(buttonWidth);
    const int available = style.metrics.titleTextWidth(width, hasActions ? 5 : 2, buttonWidth);
    if (available > 0) {
        auto *layout = pango_cairo_create_layout(context);
        auto *font = pango_font_description_new();
        pango_font_description_set_family(font, "Sans");
        pango_font_description_set_absolute_size(font, style.fontScale * 18 * PANGO_SCALE);
        pango_layout_set_font_description(layout, font);
        pango_layout_set_text(layout, title, -1);
        pango_layout_set_width(layout, available * PANGO_SCALE);
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        pango_layout_set_single_paragraph_mode(layout, true);
        int height;
        pango_layout_get_pixel_size(layout, nullptr, &height);
        const auto &ink = active ? style.text : style.inactive;
        cairo_set_source_rgba(context, ink[0], ink[1], ink[2], ink[3]);
        cairo_move_to(context, start, (style.height - height) / 2);
        pango_cairo_show_layout(context, layout);
        pango_font_description_free(font);
        g_object_unref(layout);
    }
    cairo_destroy(context);
    cairo_surface_flush(surface);
    cairo_surface_destroy(surface);
}

extern "C" void etabli_window_menu_size(
    int *width,
    int *rowHeight) {
    const auto &style = appearance();
    *rowHeight = style.height;
    *width = 9 * style.height;
}

extern "C" void etabli_draw_window_menu(
    unsigned char *pixels,
    int width,
    int rowHeight,
    unsigned enabled,
    int highlighted,
    bool maximized,
    bool fullscreen) {
    const auto &style = appearance();
    const bool french = etabli::Locale::getLocale().starts_with("fr");
    const std::array labels{
        french ? "Déplacer" : "Move",
        french ? "Redimensionner" : "Resize",
        french ? "Minimiser" : "Minimize",
        maximized || fullscreen ? (french ? "Restaurer" : "Restore") : (french ? "Maximiser" : "Maximize"),
        fullscreen ? (french ? "Quitter le plein écran" : "Exit Fullscreen") : (french ? "Plein écran" : "Fullscreen"),
        french ? "Fermer" : "Close"};
    const int height = rowHeight * static_cast<int>(labels.size()) + 2;
    auto *surface = cairo_image_surface_create_for_data(pixels, CAIRO_FORMAT_ARGB32, width, height, width * 4);
    auto *context = cairo_create(surface);
    if (style.material) {
        fill(context, 0, 0, width, height, style.outlineVariant);
        fill(context, 1, 1, width - 2, height - 2, style.title);
    } else {
        raised(context, 0, 0, width, height, style.title);
    }
    const int start = 1 + style.metrics.padding;
    const int available = width - 2 * start;
    if (available > 0) {
        auto *layout = pango_cairo_create_layout(context);
        auto *font = pango_font_description_new();
        pango_font_description_set_family(font, "Sans");
        pango_font_description_set_absolute_size(font, style.fontScale * std::min(rowHeight, 18) * PANGO_SCALE);
        pango_layout_set_font_description(layout, font);
        pango_layout_set_width(layout, available * PANGO_SCALE);
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        pango_layout_set_single_paragraph_mode(layout, true);
        for (int row = 0; row < static_cast<int>(labels.size()); ++row) {
            const int y = 1 + row * rowHeight;
            if (row == highlighted) {
                drawButtonBackground(context, 1, y, width - 2, rowHeight);
            }
            const auto &ink = (enabled & (1u << row)) ? style.text : style.inactive;
            pango_layout_set_text(layout, labels[row], -1);
            int textHeight;
            pango_layout_get_pixel_size(layout, nullptr, &textHeight);
            cairo_save(context);
            cairo_rectangle(context, 1, y, width - 2, rowHeight);
            cairo_clip(context);
            cairo_set_source_rgba(context, ink[0], ink[1], ink[2], ink[3]);
            cairo_move_to(context, start, y + (rowHeight - textHeight) / 2);
            pango_cairo_show_layout(context, layout);
            cairo_restore(context);
        }
        pango_font_description_free(font);
        g_object_unref(layout);
    }
    cairo_destroy(context);
    cairo_surface_flush(surface);
    cairo_surface_destroy(surface);
}
