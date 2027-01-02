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

module etabli.ui.style_resource;

import etabli.utils;

namespace etabli::ui {

    StyleResource::StyleResource(const std::string &resource) : UIResource{resource} { splitResString(resource); }

    void StyleResource::splitResString(const std::string &resource) {
        for (const auto &token : split(resource, ';')) {
            const auto pos = token.find('=');
            if (pos == std::string::npos) {
                continue;
            }
            const auto key = token.substr(0, pos);
            const std::string value{token.substr(pos + 1)};
            if (value.empty()) {
                continue;
            }
            if (key == "width") {
                width = stof(value);
            } else if (key == "height") {
                height = stof(value);
            } else if (key == "style") {
                if (value == "RAISED") {
                    style = RAISED;
                } else if (value == "LOWERED") {
                    style = LOWERED;
                } else if (value == "FLAT") {
                    style = FLAT;
                }
            } else if (key == "color") {
                const auto components = split(value, ',');
                if (components.size() >= 4) {
                    color = Color{
                        stof(std::string{components[0]}),
                        stof(std::string{components[1]}),
                        stof(std::string{components[2]}),
                        stof(std::string{components[3]})};
                    customColor = true;
                }
            }
        }
    }

}
