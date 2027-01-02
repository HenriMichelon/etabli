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

export module etabli.ui.image;

import etabli.context;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.resources.image;

export namespace etabli::ui {

    /**
     * A widget to display a 2D image.
     */
    class Image : public Widget {
    public:
        /**
         * Constructor with image.
         * If autosize is `false` the image is sampled to match the widget size : it's recommended to have an image with
         * mips levels
         * @param image The image to display.
         * @param autoSize Whether to automatically resize the widget to the image size.
         * @param fixedSize Widget size is fixed at creation with the resources string and never change
         */
        Image(
            const etabli::Image &image,
            bool autoSize = false,
            bool fixedSize = true);

        /**
         * Constructor without image.
         * If autosize is `false` the image is sampled to match the widget size : it's recommended to have an image with
         * mips levels
         * @param autoSize Whether to automatically resize the widget to the image size.
         * @param fixedSize Widget size is fixed at creation with the resources string and never change
         */
        Image(
            bool autoSize = false,
            bool fixedSize = true);

        /**
         * Sets whether to automatically resize the widget to the image size.
         */
        void setAutoSize(bool autoSize);

        /**
         * Returns `true` if the picture keeps the aspect ratio of its source.
         */
        auto isKeepingAspectRatio() const { return keepAspectRatio; }

        /**
         * Makes the picture keep the aspect ratio of its source.
         */
        void setKeepAspectRatio(bool keepAspectRatio = true);

        /**
         * Returns the rectangle the picture is drawn in
         */
        Rect getDrawingRect() const;

        /**
         * Sets the image color tint.
         */
        void setColor(const Color &color);

        /**
         * Returns the image color tint.
         */
        auto getColor() const { return color; }

        /**
         * Sets the image to display.
         */
        void setImage(const etabli::Image &image);

        /**
         * Sets the image URI to load and display.
         */
        void setImage(const std::string &uri);

        /**
         * Resizes the widget; ignored when fixedSize was set at construction.
         */
        void setSize(
            float width,
            float height) override;

        /**
         * Returns the currently displayed image.
         */
        auto getImage() const { return image; }

    protected:
        void eventAttach() override;

    private:
        Color color{1.0f};
        bool autoSize;
        bool fixedSize;
        bool keepAspectRatio{false};
        const etabli::Image *image{nullptr};
        bool pendingSize{false};
        float pendingWidth{0.0f};
        float pendingHeight{0.0f};

        void autoResize();
    };
}
