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

export module etabli.ui.icon_image;

import std;
import etabli.resources.image;
import etabli.ui.core;
import etabli.ui.icon;

export namespace etabli::ui {

    /**
     * %An Icon displaying a 2D image fitted into the widget rectangle.
     */
    class IconImage : public Icon {
    public:
        IconImage();

        /**
         * Constructs an icon displaying an already loaded image.
         */
        IconImage(const etabli::Image &image);

        /**
         * Constructs an icon displaying the image loaded from the given URI.
         */
        IconImage(const std::string &uri);

        /**
         * Displays an already loaded image.
         */
        void setImage(const etabli::Image &image);

        /**
         * Loads and displays an image.
         */
        void setImage(const std::string &uri);

        /**
         * Returns the displayed image or nullptr when the icon is empty.
         */
        auto getImage() const { return image; }

        float getSourceRatio() const override;

    private:
        const etabli::Image *image{nullptr};
    };
}
