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
#ifdef _WIN32
#include <windows.h>
#elif defined(USE_SDL3)
#include <SDL3/SDL_video.h>
#endif

module etabli.ui.core;

import std;
import etabli.types;
import etabli.utils;
import etabli.ui.style_classic;
import etabli.ui.style_material;

namespace etabli::ui {
    SystemTheme Style::getSystemTheme() {
#ifdef _WIN32
        DWORD light = 1;
        DWORD size = sizeof(light);
        if (RegGetValueW(
                HKEY_CURRENT_USER,
                L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                L"AppsUseLightTheme",
                RRF_RT_REG_DWORD,
                nullptr,
                &light,
                &size) == ERROR_SUCCESS) {
            return light ? SystemTheme::LIGHT : SystemTheme::DARK;
        }
#elif defined(USE_SDL3)
        switch (SDL_GetSystemTheme()) {
        case SDL_SYSTEM_THEME_LIGHT:
            return SystemTheme::LIGHT;
        case SDL_SYSTEM_THEME_DARK:
            return SystemTheme::DARK;
        default:
            break;
        }
#endif
        return SystemTheme::UNKNOWN;
    }

    std::shared_ptr<Style> Style::create(const std::string &name) {
        std::shared_ptr<Style> style;
        if (name == "3D") {
            style = std::make_shared<StyleClassic>();
        } else if (name == "material") {
            style = std::make_shared<StyleMaterial>();
        }
        if (!style) {
            throw std::runtime_error("No style named " + name);
        }
        style->init();
        style->updateOptions();
        return style;
    }

    void Style::setOption(
        const std::string &name,
        const std::string &value) {
        std::shared_ptr<StyleOption> option;
        for (const auto &opt : options) {
            if (opt->name == name) {
                option = opt;
                break;
            }
        }
        if (option == nullptr) {
            option = make_shared<StyleOption>(name);
            options.push_back(option);
        }
        option->value = value;
        updateOptions();
    }

    std::string Style::getOption(const std::string &name) const {
        std::shared_ptr<StyleOption> option;
        for (const auto &opt : options) {
            if (opt->name == name) {
                option = opt;
                break;
            }
        }
        if (option == nullptr) {
            return "";
        }
        return option->value;
    }

    void Style::updateOptions() {
        updateColorOptions();
        updateSizeOptions();
    }

    void Style::updateColorOptions() {
        focus = extractColor("color_focus", DEFAULT_SELECTED);
        selected = extractColor("color_selected", DEFAULT_SELECTED);
        highlight = extractColor("color_highlight", focus);
        fgUp = extractColor("color_foreground_up", DEFAULT_SURFACE_HIGH);
        fgDown = extractColor("color_foreground_down", DEFAULT_SURFACE);
        button = extractColor("color_button", DEFAULT_BUTTON);
        shadowDark = extractColor("color_shadow_dark", DEFAULT_SHADOW_DARK);
        shadowBright = extractColor("color_shadow_bright", DEFAULT_SHADOW_LIGHT);
        checkMarkColor = extractColor("color_check_mark", DEFAULT_CHECK_MARK);
        textColor = extractColor("color_text", DEFAULT_TEXT);
        cursor = extractColor("color_cursor", textColor);
        treeLines = extractColor("color_tree_lines", DEFAULT_TREE_LINES);
        gridLines = extractColor("color_grid_lines", shadowDark);
    }

    void Style::updateSizeOptions() {
        scrollBarSize = extractSize("size_scroll_bar", DEFAULT_SCROLL_BAR_SIZE);
        radioButtonSize = extractSize("size_radio_button", DEFAULT_RADIO_BUTTON_SIZE);
        checkBoxSize = extractSize("size_check_box", DEFAULT_CHECK_BOX_SIZE);
        treeIndentSize = extractSize("size_tree_indent", DEFAULT_TREE_INDENT_SIZE);
        sortArrowSize = extractSize("size_sort_arrow", DEFAULT_SORT_ARROW_SIZE);
        knobSize = extractSize("size_knob", DEFAULT_KNOB_SIZE);
    }

    Color Style::extractColor(
        const std::string &option,
        const float r,
        const float g,
        const float b,
        const float a) const {
        return extractColor(option, Color{r, g, b, a});
    }

    Color Style::extractColor(
        const std::string &option,
        const Color &defaultColor) const {
        const std::string opt = getOption(option);
        if (!opt.empty()) {
            const auto &rgb = split(opt, ',');
            if (rgb.size() == 3) {
                return Color{stof(std::string{rgb[0]}), stof(std::string{rgb[1]}), stof(std::string{rgb[2]}), 1.0f};
            }
            if (rgb.size() == 4) {
                return Color{
                    stof(std::string{rgb[0]}),
                    stof(std::string{rgb[1]}),
                    stof(std::string{rgb[2]}),
                    stof(std::string{rgb[3]})};
            }
        }
        return defaultColor;
    }

    float Style::extractSize(
        const std::string &option,
        const float defaultSize) const {
        const std::string opt = getOption(option);
        if (opt.empty()) {
            return defaultSize;
        }
        try {
            return std::stof(opt);
        } catch (const std::exception &) {
            return defaultSize;
        }
    }

    float Style::squareWidth(
        const Widget &widget,
        const float size) {
        return size / widget.getAspectRatio();
    }
}
