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

module etabli.edit.sources.image_editor;

import std;
import etabli.context;
import etabli.resources.image;
import etabli.resources.image_manager;
import etabli.resources.svg;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.icon_svg;
import etabli.ui.image;

namespace etabli::edit {
    namespace {
        std::u8string imageExtension(const std::filesystem::path &path) {
            auto extension = path.extension().u8string();
            std::ranges::transform(extension, extension.begin(), [](const char8_t character) {
                return character >= u8'A' && character <= u8'Z' ? static_cast<char8_t>(character - u8'A' + u8'a')
                                                                : character;
            });
            return extension;
        }
    }

    ImageEditor::ImageEditor(const std::filesystem::path &path) : Widget{WIDGET} {
        allowFocus = true;
        setTabStop(false);
        setPadding(0.0f);
        const auto filename = path.u8string();
        const std::string uri{filename.begin(), filename.end()};
        if (imageExtension(path) == u8".svg") {
            const auto svg = std::make_shared<SVG>(SVG::load(uri, SVGBounds::DOCUMENT));
            create<ui::IconSVG>(ui::Alignment::FILL, svg);
        } else {
            bitmap = ctx().images.open(uri);
            const auto preview = create<ui::Image>(ui::Alignment::FILL, *bitmap, false, false);
            preview->setKeepAspectRatio();
        }
    }

    bool ImageEditor::supports(const std::filesystem::path &path) {
        const auto extension = imageExtension(path);
        return extension == u8".png" || extension == u8".jpg" || extension == u8".jpeg" || extension == u8".svg";
    }
}
