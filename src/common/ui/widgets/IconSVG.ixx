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

export module etabli.ui.icon_svg;

import std;
import etabli.resources.svg;
import etabli.ui.core;
import etabli.ui.icon;

export namespace etabli::ui {

    /**
     * %An Icon displaying an SVG shape fitted into the widget rectangle.
     */
    class IconSVG : public Icon {
    public:
        /**
         * Constructs an empty icon.
         */
        IconSVG();

        /**
         * Constructs an icon displaying the SVG document loaded from the given URI.
         * @param uri         URI of the `.svg` document
         * @param strokeWidth Width of the stroke of a stroked documen
         * @param tolerance   Precision of the flattening of the curves
         * @param bounds      Box the drawing is fitted into, SVGBounds::CONTENT by default so
         *                    that the drawing uses all the room the widget gives it
         */
        IconSVG(
            const std::string &uri,
            float strokeWidth = SVG::DEFAULT_STROKE_WIDTH,
            float tolerance = SVG::DEFAULT_TOLERANCE,
            SVGBounds bounds = SVGBounds::CONTENT);

        /**
         * Constructs an icon displaying an already loaded SVG document.
         */
        IconSVG(const std::shared_ptr<SVG> &svg);

        /**
         * Loads and displays an SVG document.
         * @param uri         URI of the `.svg` document
         * @param strokeWidth Width of the stroke of a stroked document
         * @param tolerance   Precision of the flattening of the curves
         * @param bounds      Box the drawing is fitted into
         */
        void setSVG(
            const std::string &uri,
            float strokeWidth = SVG::DEFAULT_STROKE_WIDTH,
            float tolerance = SVG::DEFAULT_TOLERANCE,
            SVGBounds bounds = SVGBounds::CONTENT);

        /**
         * Displays an already loaded SVG document.
         */
        void setSVG(const std::shared_ptr<SVG> &svg);

        /**
         * Returns the displayed SVG document, nullptr when the icon is empty.
         */
        auto getSVG() const { return svg; }

        float getSourceRatio() const override;

        /**
         * Returns the SVG document of the given URI, parsing it on first use.
         */
        static std::shared_ptr<SVG> load(
            const std::string &uri,
            float strokeWidth = SVG::DEFAULT_STROKE_WIDTH,
            float tolerance = SVG::DEFAULT_TOLERANCE,
            SVGBounds bounds = SVGBounds::CONTENT);

        /**
         * Releases the SVG documents kept by load(). The icons still displaying one of them
         * keep it alive.
         */
        static void clearCache();

    private:
        std::shared_ptr<SVG> svg;

        static std::map<std::tuple<std::string, float, float, SVGBounds>, std::shared_ptr<SVG>> cache;
        static std::mutex cacheMutex;
    };
}
