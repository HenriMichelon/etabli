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

export module etabli.resources.svg;

import std;
import etabli.geometry_2d;
import etabli.resources.unique;

export namespace etabli {

    /**
     * Rule used to decide if a point is inside an SVG shape
     */
    enum class SVGFillRule : std::uint32_t {
        //! Inside when the winding number of the contours around the point is not zero (SVG default)
        NON_ZERO = 0,
        //! Inside when the point is enclosed by an odd number of contours
        EVEN_ODD = 1,
    };

    /**
     * Box the geometry of an SVG document is fitted into when it is normalized
     */
    enum class SVGBounds {
        DOCUMENT,
        CONTENT,
    };

    /**
     * %A 2D shape loaded from an SVG document
     */
    class SVG : public UniqueResource {
    public:
        /** One flattened line segment in the normalized [0.0, 1.0] shape space */
        struct Segment {
            //! First end of the segment
            float x0, y0;
            //! Second end of the segment
            float x1, y1;
        };

        /** One element's paint and geometry, in document order and common normalized coordinates. */
        struct Paint {
            std::shared_ptr<SVG> shape;
            Color color{0.0f, 0.0f, 0.0f, 1.0f};
            //! Use the renderer's pen RGB for currentColor or an unspecified paint.
            bool currentColor{true};
        };

        /** Default flattening tolerance as a fraction of the shape size */
        static constexpr float DEFAULT_TOLERANCE{0.002f};

        /** Grid the stroke width overrides are expressed on */
        static constexpr float STROKE_WIDTH_GRID{24.0f};

        /** Thinnest stroke width an override can ask for */
        static constexpr float MIN_STROKE_WIDTH{0.5f};

        /** Thickest stroke width an override can ask for */
        static constexpr float MAX_STROKE_WIDTH{5.0f};

        /** Stroke width of the usual icon sets */
        static constexpr float DEFAULT_STROKE_WIDTH{2.5f};

        /**
         * Loads and flattens an SVG document from a file.
         * @param uri       Path of the `.svg` document
         * @param bounds    Box the geometry is fitted into
         * @param strokeWidth Width replacing the `stroke-width` of a stroked document,
         * @param tolerance Maximum distance between a curve and the segments approximating it,
         *                  as a fraction of the shape size
         */
        static SVG load(
            const std::string &uri,
            SVGBounds bounds = SVGBounds::DOCUMENT,
            float strokeWidth = 0.0f,
            float tolerance = DEFAULT_TOLERANCE);

        /**
         * Parses and flattens an SVG document already in memory.
         * @param document  Content of the `.svg` document
         * @param bounds    Box the geometry is fitted into
         * @param strokeWidth Width replacing the `stroke-width` of a stroked document,
         * @param tolerance Maximum distance between a curve and the segments approximating it,
         *                  as a fraction of the shape size
         */
        SVG(const std::string &document,
            SVGBounds bounds = SVGBounds::DOCUMENT,
            float strokeWidth = 0.0f,
            float tolerance = DEFAULT_TOLERANCE);

        /** Returns the flattened geometry in the normalized [0.0, 1.0] shape space */
        const auto &getSegments() const { return segments; }

        /** Returns the separately painted elements, preserving their colors and opacity. */
        const auto &getPaints() const { return paints; }

        /** Returns the rule used to decide if a point is inside the shape */
        auto getFillRule() const { return fillRule; }

        /**
         * Returns the width of the stroke
         */
        auto getStrokeWidth() const { return strokeWidth; }

        /** Returns the width/height ratio of the box the geometry was fitted into */
        auto getAspectRatio() const { return aspectRatio; }

        /** Returns true when the document contains no usable geometry */
        auto isEmpty() const { return segments.empty(); }

    private:
        SVG() = default;
        std::vector<Paint> paints;
        std::vector<Segment> segments;
        SVGFillRule fillRule{SVGFillRule::NON_ZERO};
        float strokeWidth{0.0f};
        float aspectRatio{1.0f};
    };
    bool containsSVGPoint(
        const SVG &shape,
        float x,
        float y);
}
