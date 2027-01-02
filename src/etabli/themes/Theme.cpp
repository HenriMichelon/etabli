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

module etabli.app.theme;

import std;
import etabli.locale;
import etabli.ui.directory_views;
import etabli.ui.icon_grid;
import etabli.ui.ruler_popup;
import etabli.ui.calendar;
import etabli.geometry_2d;
import etabli.json;
import etabli.resources.font;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.icon_svg;
import etabli.ui.monospace_font;
import etabli.ui.theme_document;
import etabli.window_decoration_metrics;

namespace etabli::theme {
    namespace {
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
            const JsonValue &object,
            const std::string &key) {
            const auto number = readNumber(object[key], key);
            if (number < 0.0f) {
                throw std::runtime_error(std::format("'{}' must be non-negative", key));
            }
            return number;
        }

        Size readSize(
            const JsonValue &object,
            const std::string &key) {
            const auto value = object[key];
            if (!value.isArray() || value.getSize() != 2) {
                throw std::runtime_error(std::format("'{}' must be an array of width and height", key));
            }
            return {readLength(value[0], key), readLength(value[1], key)};
        }

        Rect readRect(
            const JsonValue &object,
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

        ThemeLayout readLayout(
            const JsonValue &layout,
            const ui::ThemeDocument &document) {
            return {
                .desktopPadding = readSpacing(layout, "desktopPadding"),
                .statusBarHeight = document.size("barHeight"),
                .statusBarPadding = document.size("compactPadding"),
                .quitButtonSize = readSize(layout, "quitButtonSize"),
                .quitIconSize = {document.size("icon"), document.size("icon")},
                .desktopIconSize = readSize(layout, "desktopIconSize"),
                .glyphSize = readSize(layout, "glyphSize"),
                .iconPadding = document.size("compactPadding"),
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
            const JsonValue &chrome,
            const std::string &key) {
            auto value = chrome[key].getString();
            if (value != "FLAT" && value != "RAISED" && value != "LOWERED") {
                throw std::runtime_error(std::format("'{}' must be FLAT, RAISED or LOWERED", key));
            }
            return value;
        }

        ThemeChrome readChrome(
            const JsonValue &chrome,
            const ui::ThemeDocument &document) {
            return {
                .statusBar = readRelief(chrome, "statusBar"),
                .desktopIcon = readRelief(chrome, "desktopIcon"),
                .categoryFrame = readRelief(chrome, "categoryFrame"),
                .categoryTitle = readRelief(chrome, "categoryTitle"),
                .categoryScrollTrack = readRelief(chrome, "categoryScrollTrack"),
                .categoryScrollThumb = readRelief(chrome, "categoryScrollThumb"),
                .categoryGrip = readRelief(chrome, "categoryGrip"),
                .quitIcon = document.icon("etabli", "quit"),
                .categoryCloseIcon = document.icon("etabli", "close"),
                .categoryGripIcon = document.icon("etabli", "categoryGripIcon"),
            };
        }

        std::string sizeResource(Size size) { return std::format("width={};height={}", size.width, size.height); }

        WindowDecorationMetrics<float> decorationMetrics(const ThemeLayout &layout) {
            return {
                .titleButtonSize = layout.categoryCloseButtonSize.height,
                .titleIconSize = layout.categoryCloseIconSize.height,
                .resizeBarHeight = layout.categoryGripHeight,
                .resizeIconSize = layout.categoryGripIconSize.height,
                .padding = layout.categoryTitlePadding,
            };
        }

        std::string withColor(
            std::string resource,
            const std::optional<Color> &color) {
            if (color) {
                resource += ";color=" + ui::ThemeDocument::formatColor(*color);
            }
            return resource;
        }
    }

    Theme::Theme(
        std::string_view id,
        std::string_view iconThemeId,
        std::string_view cursorThemeId)
        : id{id},
          iconThemeId{iconThemeId},
          cursorThemeId{cursorThemeId},
          document{ui::ThemeDocument::load(
              id,
              iconThemeId,
              cursorThemeId)} {
        const auto root = document.getRoot();
        const auto etabli = root["etabli"];
        layout = readLayout(etabli["layout"], document);
        chrome = readChrome(etabli["chrome"], document);
        const auto colors = root["colors"];
        const auto desktopColors = etabli["colors"];
        desktopBackground = ui::ThemeDocument::readColor(colors["background"]);
        statusBarBackground = ui::ThemeDocument::readColor(colors["foreground"]);
        categoryTitleBackground = statusBarBackground;
        iconSelection = ui::ThemeDocument::readColor(colors["selection"]);
        categoryFrameBackground = ui::ThemeDocument::readColor(desktopColors["categoryFrameBackground"]);
        floatingWindowBackground = ui::ThemeDocument::readColor(desktopColors["floatingWindowBackground"]);
        inactiveTitleText = ui::ThemeDocument::readColor(desktopColors["inactiveTitleText"]);
    }

    LockScreenLayout Theme::getLockScreenLayout() const {
        const auto row = getSettingsFieldHeight();
        const auto padding = getFormWindowPadding();
        const auto spacing = std::max(layout.categoryTitlePadding, padding * 0.5f);
        const auto iconSide = 1.5f * row;
        const auto headerHeight = iconSide + 2.0f * spacing;
        const auto fieldHeight = 1.4f * row;
        const auto statusHeight = 1.25f * row;
        return {
            .size =
                {layout.categoryMinimumSize.width + 6.0f * row,
                 headerHeight + row + fieldHeight + statusHeight +
                     2.0f * (spacing + padding + layout.categoryFramePadding)},
            .padding = padding,
            .spacing = spacing,
            .headerHeight = headerHeight,
            .iconSide = iconSide,
            .labelHeight = row,
            .fieldHeight = fieldHeight,
            .statusHeight = statusHeight,
            .titleScale = 1.3f * getFontScale(),
            .statusScale = 0.9f * getFontScale(),
        };
    }

    std::string Theme::getLockScreenHeaderResource() const {
        return withColor(
            std::format("height={};style={}", getLockScreenLayout().headerHeight, chrome.categoryTitle),
            categoryTitleBackground);
    }

    std::optional<Color> Theme::getLockScreenErrorColor() const {
        const auto colors = document.getRoot()["colors"];
        return ui::ThemeDocument::readColor(colors["textError"]);
    }

    ui::FloatingWindowStyle Theme::createLockScreenWindowStyle() const {
        return createUnscrollableWorkbenchWindowStyle();
    }

    ui::FloatingWindowStyle Theme::createUnscrollableWorkbenchWindowStyle() const {
        auto style = createWorkbenchWindowStyle();
        style.scrollStyle.reset();
        style.sideRailResource.clear();
        return style;
    }

    std::shared_ptr<ui::Style> Theme::createStyle() const { return document.createStyle(); }

    std::shared_ptr<Font> Theme::getListFont() const {
        if (!listFont) {
            listFont = ui::createMonospaceFont();
            if (const auto threshold = document.fontSdfThreshold("monospaceSdfThreshold")) {
                listFont->setOutlineThreshold(*threshold);
            }
            listFont->setSdfEdgeWidth(getFontSdfEdgeWidth());
        }
        return listFont;
    }

    float Theme::getFontScale() const { return document.fontScale(); }

    float Theme::getIconScale() const { return document.size("iconScale"); }

    float Theme::getIconStrokeWidth() const { return document.size("iconStrokeWidth"); }

    std::optional<float> Theme::getFontSdfThreshold() const {
        return document.fontSdfThreshold("interfaceSdfThreshold");
    }

    float Theme::getFontSdfEdgeWidth() const { return document.fontSdfThreshold("sdfEdgeWidth").value_or(1.0f); }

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

    std::string Theme::getTitleActionButtonResource() const {
        const auto size = decorationMetrics(layout).titleButtonSize;
        return sizeResource({size, size});
    }

    std::string Theme::getTitleActionIconResource() const {
        const auto size = decorationMetrics(layout).titleIconSize;
        return sizeResource({size, size});
    }

    ui::CalendarStyle Theme::getCalendarStyle() const {
        return {
            .width = layout.statusBarHeight * 10.0f,
            .height = layout.statusBarHeight * 7.0f,
            .cellPadding = layout.statusBarPadding,
            .panelResource = withColor("style=" + chrome.categoryFrame, categoryFrameBackground),
            .todayResource = getDirectorySelectionResource(),
            .iconResource = getQuitIconResource(),
            .previousIcon = iconPath("arrow-left.svg").string(),
            .nextIcon = iconPath("arrow-right.svg").string(),
            .iconScale = getIconScale(),
            .iconStrokeWidth = getIconStrokeWidth(),
        };
    }

    ui::RulerPopupStyle Theme::getZoomRulerPopupStyle() const {
        return {
            .width = layout.statusBarHeight * 2.0f / 3.0f,
            .height = layout.statusBarHeight * 5.0f,
            .panelResource = withColor("style=" + chrome.categoryFrame, categoryFrameBackground),
            .backgroundOpacity = 0.5f,
        };
    }

    std::string Theme::getDirectoryToolbarResource() const { return std::format("height={}", layout.statusBarHeight); }

    std::string Theme::getDirectoryButtonResource() const {
        return sizeResource({layout.statusBarHeight, layout.statusBarHeight});
    }

    std::string Theme::getDirectoryInputResource() const { return std::format("height={}", layout.statusBarHeight); }

    std::string Theme::getDirectorySelectionResource() const { return withColor("style=FLAT", iconSelection); }

    std::string Theme::getDirectoryAreaSelectionResource() const {
        const auto color = iconSelection.value_or(statusBarBackground.value_or(Color{}));
        return withColor("style=FLAT", color.withAlpha(1.0f));
    }

    ui::IconGridStyle Theme::createWorkbenchIconGridStyle() const {
        return {
            .itemWidth = layout.desktopIconSize.width,
            .itemHeight = layout.desktopIconSize.height,
            .itemPadding = layout.iconPadding,
            .itemResource = getDesktopIconResource(),
            .glyphWidth = layout.glyphSize.width,
            .glyphHeight = layout.glyphSize.height,
        };
    }

    ui::DirectoryViewsStyle Theme::createDirectoryViewsStyle() const {
        return {
            .icons = createWorkbenchIconGridStyle(),
            .selectionResource = getDirectorySelectionResource(),
            .listFont = getListFont(),
            .fontScale = getFontScale(),
            .rowHeight = layout.statusBarHeight,
            .nameColumn = _T("etabli_column_name"),
        };
    }

    ui::DirectoryColumnStyle Theme::createDirectoryColumnStyle() const {
        const auto widths = getDirectoryColumnWidths();
        return {
            .typeColumn = _T("etabli_column_type"),
            .sizeColumn = _T("etabli_column_size"),
            .dateColumn = _T("etabli_column_date"),
            .typeWidth = widths.type,
            .sizeWidth = widths.size,
            .dateWidth = widths.date,
            .folderLabel = _T("etabli_folder"),
            .fileLabel = _T("etabli_file"),
            .sizeUnits =
                {
                    _T("etabli_bytes"),
                    _T("etabli_kibibytes"),
                    _T("etabli_mebibytes"),
                    _T("etabli_gibibytes"),
                    _T("etabli_tebibytes"),
                    _T("etabli_pebibytes"),
                    _T("etabli_exbibytes"),
                },
            .decimalSeparator = _T("etabli_decimal_separator"),
        };
    }

    DirectoryColumnWidths Theme::getDirectoryColumnWidths() const {
        return {
            .type = layout.statusBarHeight * 2.5f,
            .size = layout.statusBarHeight * 2.5f,
            .date = layout.statusBarHeight * 4.0f,
        };
    }

    float Theme::getDirectoryMinimumWidth() const {
        const auto widths = getDirectoryColumnWidths();
        return widths.type + widths.size + widths.date + layout.statusBarHeight * 3.0f + layout.categoryScrollWidth;
    }

    ui::FloatingWindowStyle Theme::createWorkbenchWindowStyle() const { return document.createWorkbenchWindowStyle(); }
}
