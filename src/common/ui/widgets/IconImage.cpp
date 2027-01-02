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

module etabli.ui.icon_image;

import etabli.context;

namespace etabli::ui {

    IconImage::IconImage() : Icon{ICONIMAGE} {}

    IconImage::IconImage(const etabli::Image &image) : Icon{ICONIMAGE} { setImage(image); }

    IconImage::IconImage(const std::string &uri) : Icon{ICONIMAGE} { setImage(uri); }

    void IconImage::setImage(const etabli::Image &image) {
        if (this->image == &image) {
            return;
        }
        this->image = &image;
        refresh();
    }

    void IconImage::setImage(const std::string &uri) { setImage(ctx().images.load(uri)); }

    float IconImage::getSourceRatio() const {
        if ((image == nullptr) || (image->getHeight() == 0)) {
            return 0.0f;
        }
        return static_cast<float>(image->getWidth()) / static_cast<float>(image->getHeight());
    }

}
