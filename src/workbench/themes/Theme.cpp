module etabli.workbench.theme;

import std;
import etabli.geometry_2d;
import etabli.json;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.icon_svg;

namespace etabli::workbench::theme {
    namespace {
        struct ThemeSection {
            JsonValue base;
            JsonValue overrides;

            JsonValue operator[](const std::string &key) const {
                const auto value = overrides[key];
                return value.isValid() ? value : base[key];
            }
        };

        JsonDocument readTheme(
            const std::filesystem::path &path,
            bool allowEmpty) {
            try {
                std::ifstream stream{path};
                if (!stream) {
                    throw std::runtime_error("Cannot open file");
                }
                stream >> std::ws;
                auto document = allowEmpty && stream.eof() && !stream.bad() ? JsonDocument::parse("{}")
                                                                            : JsonDocument::parse(stream);
                if (!document.getRoot().isObject()) {
                    throw std::runtime_error("Expected a theme object");
                }
                return document;
            } catch (const std::runtime_error &error) {
                throw std::runtime_error(std::format("Workbench theme '{}': {}", path.string(), error.what()));
            }
        }

        ThemeSection readSection(
            const ThemeSection &root,
            const std::string &key) {
            const ThemeSection section{root.base[key], root.overrides[key]};
            if ((section.base.isValid() && !section.base.isObject()) ||
                (section.overrides.isValid() && !section.overrides.isObject())) {
                throw std::runtime_error(std::format("Expected a '{}' object", key));
            }
            return section;
        }

        float readNumber(
            const JsonValue &value,
            std::string_view key) {
            const auto number = value.getFloat();
            if (!value.isNumber() || !std::isfinite(number)) {
                throw std::runtime_error(std::format("'{}' must contain finite numbers", key));
            }
            return number;
        }

        float readLength(
            const JsonValue &value,
            std::string_view key) {
            const auto number = readNumber(value, key);
            if (number <= 0.0f) {
                throw std::runtime_error(std::format("'{}' must contain positive lengths", key));
            }
            return number;
        }

        float readSpacing(
            const ThemeSection &object,
            const std::string &key) {
            const auto number = readNumber(object[key], key);
            if (number < 0.0f) {
                throw std::runtime_error(std::format("'{}' must be non-negative", key));
            }
            return number;
        }

        Size readSize(
            const ThemeSection &object,
            const std::string &key) {
            const auto value = object[key];
            if (!value.isArray() || value.getSize() != 2) {
                throw std::runtime_error(std::format("'{}' must be an array of width and height", key));
            }
            return {readLength(value[0], key), readLength(value[1], key)};
        }

        Rect readRect(
            const ThemeSection &object,
            const std::string &key) {
            const auto value = object[key];
            if (!value.isArray() || value.getSize() != 4) {
                throw std::runtime_error(std::format("'{}' must be an array of x, y, width and height", key));
            }
            return {
                readNumber(value[0], key),
                readNumber(value[1], key),
                readLength(value[2], key),
                readLength(value[3], key),
            };
        }

        ThemeLayout readLayout(const ThemeSection &layout) {
            return {
                .desktopPadding = readSpacing(layout, "desktopPadding"),
                .statusBarHeight = readLength(layout["statusBarHeight"], "statusBarHeight"),
                .statusBarPadding = readSpacing(layout, "statusBarPadding"),
                .quitButtonSize = readSize(layout, "quitButtonSize"),
                .quitIconSize = readSize(layout, "quitIconSize"),
                .desktopIconSize = readSize(layout, "desktopIconSize"),
                .glyphSize = readSize(layout, "glyphSize"),
                .iconPadding = readSpacing(layout, "iconPadding"),
                .categoryInitialRect = readRect(layout, "categoryInitialRect"),
                .categoryMinimumSize = readSize(layout, "categoryMinimumSize"),
                .categoryCascadeOffset = readSpacing(layout, "categoryCascadeOffset"),
                .categoryFramePadding = readSpacing(layout, "categoryFramePadding"),
                .categoryTitleHeight = readLength(layout["categoryTitleHeight"], "categoryTitleHeight"),
                .categoryTitlePadding = readSpacing(layout, "categoryTitlePadding"),
                .categoryCloseButtonSize = readSize(layout, "categoryCloseButtonSize"),
                .categoryCloseIconSize = readSize(layout, "categoryCloseIconSize"),
                .categoryScrollWidth = readLength(layout["categoryScrollWidth"], "categoryScrollWidth"),
                .categoryRowHeight = readLength(layout["categoryRowHeight"], "categoryRowHeight"),
                .categoryGripHeight = readLength(layout["categoryGripHeight"], "categoryGripHeight"),
                .categoryGripIconSize = readSize(layout, "categoryGripIconSize"),
                .categoryResizeEdge = readSpacing(layout, "categoryResizeEdge"),
            };
        }

        std::string readRelief(
            const ThemeSection &chrome,
            const std::string &key) {
            auto value = chrome[key].getString();
            if (value != "FLAT" && value != "RAISED" && value != "LOWERED") {
                throw std::runtime_error(std::format("'{}' must be FLAT, RAISED or LOWERED", key));
            }
            return value;
        }

        std::string readIcon(
            const ThemeSection &chrome,
            const std::string &key) {
            auto value = chrome[key].getString();
            if (!value.ends_with(".svg") || value.contains('\0') || value.find_first_of("/\\:") != std::string::npos) {
                throw std::runtime_error(std::format("'{}' must be an SVG file name", key));
            }
            return value;
        }

        ThemeChrome readChrome(const ThemeSection &chrome) {
            return {
                .statusBar = readRelief(chrome, "statusBar"),
                .desktopIcon = readRelief(chrome, "desktopIcon"),
                .categoryFrame = readRelief(chrome, "categoryFrame"),
                .categoryTitle = readRelief(chrome, "categoryTitle"),
                .categoryScrollTrack = readRelief(chrome, "categoryScrollTrack"),
                .categoryScrollThumb = readRelief(chrome, "categoryScrollThumb"),
                .categoryGrip = readRelief(chrome, "categoryGrip"),
                .quitIcon = readIcon(chrome, "quitIcon"),
                .categoryCloseIcon = readIcon(chrome, "categoryCloseIcon"),
                .categoryGripIcon = readIcon(chrome, "categoryGripIcon"),
            };
        }

        std::string sizeResource(Size size) { return std::format("width={};height={}", size.width, size.height); }

        std::optional<Color> readColor(
            const ThemeSection &colors,
            const std::string &key) {
            const auto value = colors[key];
            if (!value.isValid()) {
                return std::nullopt;
            }
            if (!value.isArray() || value.getSize() != 4) {
                throw std::runtime_error(std::format("Color '{}' must be an RGBA array", key));
            }

            std::array<float, 4> components{};
            for (std::size_t index = 0; index < components.size(); ++index) {
                const auto component = value[index];
                const auto channel = component.getFloat();
                if (!component.isNumber() || !(channel >= 0.0f && channel <= 1.0f)) {
                    throw std::runtime_error(std::format("Color '{}' has a component outside [0, 1]", key));
                }
                components[index] = channel;
            }

            const auto linear = [](float channel) {
                return channel <= 0.04045f ? channel / 12.92f : std::pow((channel + 0.055f) / 1.055f, 2.4f);
            };
            return Color{linear(components[0]), linear(components[1]), linear(components[2]), components[3]};
        }

        std::string formatColor(const Color &color) {
            return std::format("{},{},{},{}", color.r, color.g, color.b, color.a);
        }

        std::string withColor(
            std::string resource,
            const std::optional<Color> &color) {
            if (color) {
                resource += ";color=" + formatColor(*color);
            }
            return resource;
        }
    }

    Theme::Theme(
        const std::filesystem::path &basePath,
        const std::filesystem::path &themePath) {
        const auto base = readTheme(basePath, false);
        const auto theme = readTheme(themePath, true);
        const ThemeSection root{base.getRoot(), theme.getRoot()};
        try {
            styleName = root["style"].getString(ui::Style::DEFAULT_STYLE);
            layout = readLayout(readSection(root, "layout"));
            chrome = readChrome(readSection(root, "chrome"));
            const auto colors = readSection(root, "colors");
            constexpr std::array styleOptions{
                std::pair{"text", "color_text"},
                std::pair{"button", "color_button"},
                std::pair{"styleShadowDark", "color_shadow_dark"},
                std::pair{"styleShadowLight", "color_shadow_bright"},
            };
            for (const auto &[key, option] : styleOptions) {
                if (const auto color = readColor(colors, key)) {
                    styleColors.emplace(option, *color);
                }
            }

            desktopBackground = readColor(colors, "desktopBackground");
            statusBarBackground = readColor(colors, "statusBarBackground");
            categoryFrameBackground = readColor(colors, "categoryFrameBackground");
            categoryTitleBackground = readColor(colors, "categoryTitleBackground");
            iconSelection = readColor(colors, "iconSelection");
            inactiveTitleText = readColor(colors, "inactiveTitleText");
        } catch (const std::runtime_error &error) {
            throw std::runtime_error(
                std::format("Workbench themes '{}' and '{}': {}", basePath.string(), themePath.string(), error.what()));
        }
    }

    std::shared_ptr<ui::Style> Theme::createStyle() const {
        auto style = ui::Style::create(styleName);
        for (const auto &[option, color] : styleColors) {
            style->setOption(option, formatColor(color));
        }
        return style;
    }

    std::string Theme::getStatusBarResource() const {
        return withColor(
            std::format("height={};style={}", layout.statusBarHeight, chrome.statusBar),
            statusBarBackground);
    }

    std::string Theme::getQuitButtonResource() const { return sizeResource(layout.quitButtonSize); }

    std::string Theme::getQuitIconResource() const { return sizeResource(layout.quitIconSize); }

    std::string Theme::getDesktopIconResource() const {
        return withColor(sizeResource(layout.desktopIconSize) + ";style=" + chrome.desktopIcon, iconSelection);
    }

    std::string Theme::getGlyphResource() const { return sizeResource(layout.glyphSize); }

    std::string Theme::getCategoryScrollTrackResource() const { return "style=" + chrome.categoryScrollTrack; }

    std::string Theme::getCategoryScrollThumbResource() const { return "style=" + chrome.categoryScrollThumb; }

    ui::FloatingWindowStyle Theme::createCategoryWindowStyle(const std::filesystem::path &iconDirectory) const {
        return {
            .frameResource = withColor("style=" + chrome.categoryFrame, categoryFrameBackground),
            .titleResource = withColor(
                std::format("height={};style={}", layout.categoryTitleHeight, chrome.categoryTitle),
                categoryTitleBackground),
            .closeButtonResource = sizeResource(layout.categoryCloseButtonSize),
            .closeIconResource = sizeResource(layout.categoryCloseIconSize),
            .sideRailResource = std::format("width={}", layout.categoryScrollWidth),
            .gripResource = std::format("height={};style={}", layout.categoryGripHeight, chrome.categoryGrip),
            .gripIconResource = sizeResource(layout.categoryGripIconSize),
            .closeIcon = ui::IconSVG::load((iconDirectory / chrome.categoryCloseIcon).string()),
            .gripIcon = ui::IconSVG::load((iconDirectory / chrome.categoryGripIcon).string()),
            .inactiveTitleColor = inactiveTitleText,
            .framePadding = layout.categoryFramePadding,
            .titlePadding = layout.categoryTitlePadding,
            .resizeEdge = layout.categoryResizeEdge,
        };
    }
}
