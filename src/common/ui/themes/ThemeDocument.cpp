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

module etabli.ui.theme_document;

import std;
import etabli.resources.cursor_images;
import etabli.ui.icon_svg;
import etabli.ui.icon_theme;
import etabli.ui.floating_window;
import etabli.geometry_2d;
import etabli.json;
import etabli.ui.core;
import etabli.utils;

namespace etabli::ui {
    ThemeDocument::ThemeDocument(
        JsonDocument document,
        std::shared_ptr<const IconTheme> iconTheme,
        std::string cursorSet)
        : document{std::move(document)},
          cursorSet{std::move(cursorSet)},
          iconTheme{std::move(iconTheme)} {}

    ThemeDocument ThemeDocument::load(
        std::string_view id,
        std::string_view iconThemeId,
        std::string_view cursorSetId) {
        if (id.empty() || !std::ranges::all_of(id, [](const char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                       c == '_';
            })) {
            throw std::runtime_error("Invalid theme identifier");
        }
        const auto path = getResourceDirectory() / "themes" / (std::string{id} + ".json");
        std::ifstream stream{path};
        if (!stream) {
            throw std::runtime_error(std::format("Cannot open theme '{}'", path.string()));
        }
        auto document = JsonDocument::parse(stream);
        if (!document.getRoot().isObject() || document.getRoot().getString("name", "").empty()) {
            throw std::runtime_error(std::format("Invalid theme '{}'", path.string()));
        }
        const auto configuredIconTheme = document.getRoot()["iconTheme"].getString();
        auto iconTheme = std::make_shared<const IconTheme>(IconTheme::load(
            getResourceDirectory() / "icons",
            iconThemeId.empty() ? std::string_view{configuredIconTheme} : iconThemeId));
        if (!cursorSetId.empty() && !isCursorSetAvailable(cursorSetId)) {
            throw std::runtime_error(std::format("Unknown cursor theme '{}'", cursorSetId));
        }
        auto cursorSet = cursorSetId.empty() ? document.getRoot().getString("cursorSet", "") : std::string{cursorSetId};
        return {std::move(document), std::move(iconTheme), std::move(cursorSet)};
    }

    std::vector<ThemeInfo> ThemeDocument::available() {
        std::vector<ThemeInfo> themes;
        std::error_code error;
        for (std::filesystem::directory_iterator entry{getResourceDirectory() / "themes", error}, end;
             entry != end && !error;
             entry.increment(error)) {
            const auto &path = entry->path();
            if (path.extension() == ".json") {
                const auto id = path.stem().string();
                try {
                    const auto theme = load(id);
                    themes.push_back({id, theme.getRoot().getString("name", "")});
                } catch (const std::exception &) {
                    continue;
                }
            }
        }
        std::ranges::sort(themes, {}, &ThemeInfo::id);
        return themes;
    }

    JsonValue ThemeDocument::getRoot() const { return document.getRoot(); }

    float ThemeDocument::size(const std::string &key) const {
        const auto value = getRoot()["sizes"][key];
        const auto number = value.getFloat();
        if (!value.isNumber() || !std::isfinite(number) || number <= 0.0f) {
            throw std::runtime_error(std::format("Invalid theme size '{}'", key));
        }
        return number;
    }

    float ThemeDocument::fontScale() const {
        const auto value = getRoot()["fonts"]["interfaceScale"];
        const auto scale = value.getFloat();
        if (!value.isNumber() || !std::isfinite(scale) || scale <= 0.0f) {
            throw std::runtime_error("Invalid interface font scale");
        }
        return scale;
    }

    std::optional<float> ThemeDocument::fontSdfThreshold(const std::string &key) const {
        const auto value = getRoot()["fonts"][key];
        if (!value.isValid()) {
            return std::nullopt;
        }
        const auto setting = value.getFloat();
        if (!value.isNumber() || !(setting > 0.0f && setting <= 1.0f)) {
            throw std::runtime_error(std::format("Invalid theme font parameter '{}'", key));
        }
        return setting;
    }

    std::string ThemeDocument::icon(
        const std::string &application,
        const std::string &role) const {
        return iconTheme->icon(application, role);
    }

    Color ThemeDocument::srgbToLinear(const Color &color) {
        const auto convert = [](float channel) {
            return channel <= 0.04045f ? channel / 12.92f : std::pow((channel + 0.055f) / 1.055f, 2.4f);
        };
        return {convert(color.r), convert(color.g), convert(color.b), color.a};
    }

    std::optional<Color> ThemeDocument::readColor(
        const JsonValue &value,
        bool convertToLinear) {
        if (!value.isValid()) {
            return std::nullopt;
        }
        if (!value.isArray() || value.getSize() != 4) {
            throw std::runtime_error("Expected a theme RGBA color");
        }
        std::array<float, 4> components{};
        for (std::size_t index = 0; index < components.size(); ++index) {
            const auto component = value[index];
            const auto channel = component.getFloat();
            if (!component.isNumber() || !(channel >= 0.0f && channel <= 1.0f)) {
                throw std::runtime_error("Expected a theme color channel in [0, 1]");
            }
            components[index] = channel;
        }
        const Color color{components[0], components[1], components[2], components[3]};
        return convertToLinear ? srgbToLinear(color) : color;
    }

    std::string ThemeDocument::formatColor(const Color &color) {
        return std::format("{},{},{},{}", color.r, color.g, color.b, color.a);
    }

    std::shared_ptr<Style> ThemeDocument::createStyle() const {
        const auto root = getRoot();
        auto style = Style::create(root.getString("style", Style::DEFAULT_STYLE));
        style->setCursorSet(cursorSet);
        const auto colors = root["colors"];
        constexpr std::array mapping{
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
            if (const auto color = readColor(colors[key])) {
                style->setOption(option, formatColor(*color));
            }
        }
        return style;
    }

    FloatingWindowStyle ThemeDocument::createWorkbenchWindowStyle() const {
        const auto root = getRoot();
        const auto desktop = root["etabli"];
        const auto layout = desktop["layout"];
        const auto chrome = desktop["chrome"];
        const auto colors = root["colors"];
        const auto desktopColors = desktop["colors"];
        const auto titleBackground = readColor(colors["foreground"]);
        const auto frame = readColor(desktopColors["categoryFrameBackground"]);
        const auto floating = readColor(desktopColors["floatingWindowBackground"]);
        const auto button = readColor(colors["button"]);
        const auto resizeBarHeight = layout.getFloat("categoryGripHeight", 18.0f);
        const auto titleButton = layout.getFloat2("categoryCloseButtonSize", {18.0f, 18.0f})[1];
        const auto titleIcon = layout.getFloat2("categoryCloseIconSize", {11.0f, 11.0f})[1];
        const auto gripIcon = layout.getFloat2("categoryGripIconSize", {8.0f, 10.0f})[1];
        const auto titlePadding = layout.getFloat("categoryTitlePadding", 2.0f);
        const auto strokeWidth = size("iconStrokeWidth");
        const auto square = [](float side) { return std::format("width={0};height={0}", side); };
        const auto withColor = [](std::string resource, const std::optional<Color> &color) {
            if (color) {
                resource += ";color=" + formatColor(*color);
            }
            return resource;
        };
        return {
            .frameResource = withColor(
                "style=" + chrome.getString("categoryFrame", "FLAT"),
                floating ? floating : frame),
            .titleResource = withColor(
                std::format(
                    "height={};style={}",
                    layout.getFloat("categoryTitleHeight", 27.0f),
                    chrome.getString("categoryTitle", "FLAT")),
                titleBackground),
            .closeButtonResource = square(titleButton),
            .closeIconResource = square(titleIcon),
            .sideRailResource = std::format("width={}", layout.getFloat("categoryScrollWidth", 20.0f)),
            .resizeBarResource = withColor(
                std::format("height={};style={}", resizeBarHeight, chrome.getString("categoryGrip", "RAISED")),
                titleBackground),
            .gripResource = withColor(square(resizeBarHeight) + ";style=RAISED", button ? button : titleBackground),
            .gripIconResource = square(gripIcon),
            .closeIcon = IconSVG::load(iconTheme->resolve(icon("etabli", "close")).string(), strokeWidth),
            .gripIcon = IconSVG::load(iconTheme->resolve(icon("etabli", "categoryGripIcon")).string(), strokeWidth),
            .inactiveTitleColor = readColor(desktopColors["inactiveTitleText"]),
            .framePadding = layout.getFloat("categoryFramePadding", 0.0f),
            .titlePadding = titlePadding,
            .resizeEdge = layout.getFloat("categoryResizeEdge", 6.0f),
            .scrollStyle =
                FloatingWindowScrollStyle{
                    .trackResource = "style=" + chrome.getString("categoryScrollTrack", "FLAT"),
                    .thumbResource = "style=" + chrome.getString("categoryScrollThumb", "FLAT"),
                    .widthPixels = resizeBarHeight,
                },
            .frameControlsUsePixels = true,
        };
    }

}
