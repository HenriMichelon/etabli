module etabli.workbench.theme;

import std;
import etabli.geometry_2d;
import etabli.json;
import etabli.resources.svg;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.icon_svg;

namespace etabli::workbench::theme {
    namespace {
        std::optional<Color> readColor(
            const JsonValue &colors,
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

    Theme::Theme(const std::filesystem::path &path) {
        if (!std::filesystem::exists(path)) {
            return;
        }
        try {
            std::ifstream stream{path};
            if (!stream) {
                throw std::runtime_error("Cannot open file");
            }
            const auto document = JsonDocument::parse(stream);
            const auto root = document.getRoot();
            if (!root.isObject()) {
                throw std::runtime_error("Expected a theme object");
            }
            styleName = root.getString("style", styleName);
            const auto colors = root["colors"];
            if (colors.isValid() && !colors.isObject()) {
                throw std::runtime_error("Expected a colors object");
            }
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
            throw std::runtime_error(std::format("Workbench theme '{}': {}", path.string(), error.what()));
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
        return withColor(std::format("height={};style=RAISED", STATUS_BAR_HEIGHT), statusBarBackground);
    }

    std::string Theme::getDesktopIconResource() const {
        return withColor(std::format("width={};height=92;style=FLAT", ICON_WIDTH), iconSelection);
    }

    ui::FloatingWindowStyle Theme::createCategoryWindowStyle(const std::filesystem::path &iconDirectory) const {
        return {
            .frameResource = withColor("style=RAISED", categoryFrameBackground),
            .titleResource = withColor(
                std::format("height={};style=RAISED", CATEGORY_TITLE_HEIGHT),
                categoryTitleBackground),
            .closeButtonResource = std::string{CATEGORY_CLOSE_RESOURCE},
            .closeIconResource = std::string{CATEGORY_CLOSE_ICON_RESOURCE},
            .sideRailResource = CATEGORY_SCROLL_RAIL_RESOURCE,
            .gripResource = CATEGORY_RESIZE_RESOURCE,
            .gripIconResource = std::string{CATEGORY_RESIZE_ICON_RESOURCE},
            .closeIcon = ui::IconSVG::load((iconDirectory / "workbench-quit.svg").string()),
            .gripIcon = std::make_shared<SVG>(std::string{CATEGORY_RESIZE_SVG}),
            .inactiveTitleColor = inactiveTitleText,
            .titlePadding = CATEGORY_TITLE_PADDING,
            .resizeEdge = CATEGORY_RESIZE_EDGE,
        };
    }
}
