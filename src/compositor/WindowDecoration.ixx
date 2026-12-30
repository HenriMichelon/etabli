module;

#include <cairo.h>
#include <json-c/json.h>
#include <librsvg/rsvg.h>
#include <pango/pangocairo.h>

export module etabli.compositor.window_decoration;

import std;
import etabli.locale;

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
        int resizeBarHeight = 18;
        int resizeGripWidth = 20;
        int resizeIconWidth = 8;
        int resizeIconHeight = 10;
        bool resizeBarRaised = true;
        std::string resizeIcon = "etabli-resize.svg";
        int height = 27;
        int padding = 2;
        int buttonGap = 2;
        int buttonWidth = 18;
        int buttonHeight = 18;
        int iconWidth = 11;
        int iconHeight = 11;
        double iconStroke = 1.5;
        double fontScale = 0.7;
        std::filesystem::path icons;
        std::string closeIcon = "x.svg";
    };

    Appearance loadAppearance() {
        Appearance appearance;
        std::error_code error;
        auto root = std::filesystem::read_symlink("/proc/self/exe", error).parent_path();
        if (root.filename() == "bin") {
            root = root.parent_path();
        }
        appearance.icons = root / "icons";
        std::filesystem::path config;
        if (const auto *xdg = std::getenv("XDG_CONFIG_HOME")) {
            config = xdg;
        }
        if (!config.is_absolute()) {
            if (const auto *home = std::getenv("HOME")) {
                config = std::filesystem::path(home) / ".config";
            }
        }
        Json preference{json_object_from_file((config / "etabli/theme.json").c_str()), json_object_put};
        const auto *selected = json_object_get_string(field(preference.get(), "theme"));
        std::filesystem::path themeName = selected && *selected ? selected : "etabli3d";
        if (!std::ranges::all_of(themeName.native(), [](char character) {
                return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                       (character >= '0' && character <= '9') || character == '-' || character == '_';
            })) {
            themeName = "etabli3d";
        }
        Json theme{
            json_object_from_file((root / "themes" / themeName.replace_extension(".json")).c_str()),
            json_object_put};
        if (!theme) {
            theme.reset(json_object_from_file((root / "themes/etabli3d.json").c_str()));
        }
        if (!theme) {
            return appearance;
        }
        if (const auto *name = json_object_get_string(field(theme.get(), "style"))) {
            appearance.material = std::string_view{name} == "material";
        }
        auto *colors = field(theme.get(), "colors");
        auto *desktop = field(theme.get(), "etabli");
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
        appearance.padding = length(field(layout, "categoryTitlePadding"), appearance.padding);
        appearance.resizeBarHeight = length(field(layout, "categoryGripHeight"), appearance.resizeBarHeight);
        appearance.resizeGripWidth = length(field(layout, "categoryScrollWidth"), appearance.resizeGripWidth);
        auto *resizeIconSize = field(layout, "categoryGripIconSize");
        appearance.resizeIconWidth = length(item(resizeIconSize, 0), appearance.resizeIconWidth);
        appearance.resizeIconHeight = length(item(resizeIconSize, 1), appearance.resizeIconHeight);
        if (const auto *relief = json_object_get_string(field(field(desktop, "chrome"), "categoryGrip"))) {
            appearance.resizeBarRaised = std::string_view{relief} == "RAISED";
        }
        if (const auto *name = json_object_get_string(field(field(desktop, "icons"), "categoryGripIcon"))) {
            appearance.resizeIcon = name;
        }
        auto *button = field(layout, "categoryCloseButtonSize");
        auto *icon = field(layout, "categoryCloseIconSize");
        appearance.buttonWidth = length(item(button, 0), appearance.buttonWidth);
        appearance.buttonHeight = length(item(button, 1), appearance.buttonHeight);
        appearance.iconWidth = length(item(icon, 0), appearance.iconWidth);
        appearance.iconHeight = length(item(icon, 1), appearance.iconHeight);
        if (auto *stroke = field(field(theme.get(), "sizes"), "iconStrokeWidth")) {
            appearance.iconStroke = json_object_get_double(stroke);
        }
        if (auto *scale = field(field(theme.get(), "fonts"), "interfaceScale")) {
            appearance.fontScale = json_object_get_double(scale);
        }
        auto *close = field(field(theme.get(), "icons"), "close");
        if (!close) {
            close = field(field(desktop, "icons"), "close");
        }
        if (const auto *name = json_object_get_string(close)) {
            appearance.closeIcon = name;
        }
        return appearance;
    }

    const Appearance &appearance() {
        static const Appearance value = loadAppearance();
        return value;
    }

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
            return style.padding;
        }
        const int positionFromRight = action >= 4 ? 9 - action : action - 1;
        return width - style.padding - positionFromRight * buttonWidth - (positionFromRight - 1) * style.buttonGap;
    }

    int titleButtonWidth(
        int width,
        bool hasActions) {
        const auto &style = appearance();
        const int count = hasActions ? 6 : 3;
        const int available = width - style.padding * 2 - (count - 2) * style.buttonGap;
        return std::clamp(available / count, 1, style.buttonWidth);
    }

    void drawIcon(
        cairo_t *context,
        const char *icon,
        const RsvgRectangle &viewport,
        bool themeStroke = true) {
        const auto &style = appearance();
        auto *svg = rsvg_handle_new_from_file((style.icons / icon).c_str(), nullptr);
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
        const int y = (style.height - style.buttonHeight) / 2;
        drawButtonBackground(context, x, y, buttonWidth, style.buttonHeight);
        const RsvgRectangle viewport{
            x + (buttonWidth - style.iconWidth) / 2.0,
            y + (style.buttonHeight - style.iconHeight) / 2.0,
            static_cast<double>(style.iconWidth),
            static_cast<double>(style.iconHeight)};
        cairo_save(context);
        cairo_rectangle(context, x, y, buttonWidth, style.buttonHeight);
        cairo_clip(context);
        drawIcon(context, icon, viewport);
        cairo_restore(context);
    }

    int resizeBarProcessButtonWidth() {
        const auto &style = appearance();
        return std::min(style.buttonWidth, style.resizeBarHeight);
    }

    bool hasResizeBarProcessButtons(
        int width,
        bool resizable,
        bool canKill) {
        const auto &style = appearance();
        const int gripWidth = resizable ? style.resizeGripWidth : 0;
        return canKill && width - gripWidth >= 2 * resizeBarProcessButtonWidth() + 2 * style.padding;
    }

    void drawResizeBarProcessButton(
        cairo_t *context,
        int x,
        const char *icon) {
        const auto &style = appearance();
        const int width = resizeBarProcessButtonWidth();
        const int y = (style.resizeBarHeight - width) / 2;
        const int iconSize = std::min({width, style.iconWidth, style.iconHeight});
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

extern "C" int etabli_resize_bar_height() { return appearance().resizeBarHeight; }

extern "C" int etabli_resize_grip_width() { return appearance().resizeGripWidth; }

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
    const int height = style.resizeBarHeight;
    auto *surface = cairo_image_surface_create_for_data(pixels, CAIRO_FORMAT_ARGB32, width, height, width * 4);
    auto *context = cairo_create(surface);
    if (style.resizeBarRaised) {
        raised(context, 0, 0, width, height, style.title);
    } else {
        fill(context, 0, 0, width, height, style.title);
    }
    const int gripWidth = resizable ? std::min(width, style.resizeGripWidth) : 0;
    if (resizable) {
        const int gripHeight = std::min(height, style.buttonHeight);
        drawButtonBackground(context, width - gripWidth, (height - gripHeight) / 2, gripWidth, gripHeight);
        const RsvgRectangle viewport{
            width - (gripWidth + style.resizeIconWidth) / 2.0,
            (height - style.resizeIconHeight) / 2.0,
            static_cast<double>(style.resizeIconWidth),
            static_cast<double>(style.resizeIconHeight)};
        drawIcon(context, style.resizeIcon.c_str(), viewport);
    }
    int start = style.padding;
    if (hasResizeBarProcessButtons(width, resizable, canKill)) {
        const int buttonWidth = resizeBarProcessButtonWidth();
        drawResizeBarProcessButton(context, 0, confirming ? "x.svg" : "etabli-force-stop.svg");
        start += buttonWidth;
        if (confirming) {
            drawResizeBarProcessButton(context, buttonWidth, "etabli-confirm.svg");
            start += buttonWidth;
        }
    }
    const int available = width - gripWidth - start - style.padding;
    if ((showStats || summary) && available > 0) {
        std::string text;
        if (confirming) {
            text = std::vformat(etabli::_T("etabli_process_force_stop_confirmation"), std::make_format_args(pid));
        } else if (summary) {
            text = summary;
        } else {
            const auto processId = pid > 0 ? std::to_string(pid) : "-";
            const auto virtualMemory = statsAvailable ? formatMemory(virtualBytes) : "-";
            const auto residentMemory = statsAvailable ? formatMemory(residentBytes) : "-";
            const auto sharedMemory = sharedAvailable ? formatMemory(sharedBytes) : "-";
            const auto percent = statsAvailable && cpuPercent >= 0 ? std::format("{:.1f} %", cpuPercent) : "-";
            const auto cpuTime = statsAvailable ? std::format(
                                                      "{:02}:{:02}:{:02}",
                                                      cpuSeconds / 3600,
                                                      cpuSeconds / 60 % 60,
                                                      cpuSeconds % 60)
                                                : "-";
            text = std::vformat(
                etabli::_T("etabli_process_statistics"),
                std::make_format_args(processId, virtualMemory, residentMemory, sharedMemory, percent, cpuTime));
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
    const int top = (style.height - style.buttonHeight) / 2;
    if (y >= top && y < top + style.buttonHeight) {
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
    const int start = style.padding * 2 + buttonWidth;
    const int available = buttonX(width, hasActions ? 4 : 3, buttonWidth) - style.padding - start;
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
