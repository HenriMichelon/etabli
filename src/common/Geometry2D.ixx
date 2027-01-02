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

export module etabli.geometry_2d;

import std;

export namespace etabli {
    struct Point2D {
        float x{}, y{};
    };

    struct Color {
        float r{1}, g{1}, b{1}, a{1};

        bool operator==(const Color &) const = default;

        Color withAlpha(float alpha) const { return {r, g, b, alpha}; }
    };

    /**
     * Define a rectangular area with a bottom-left origin
     */
    struct Rect {

        /*! Bottom-Left corner X position*/
        float x{0.0f};
        /*! Bottom-Left corner Y position*/
        float y{0.0f};
        /*! Width */
        float width{0.0f};
        /*! Height  */
        float height{0.0f};

        /*! Returns true if the given point is inside the rect */
        inline bool contains(
            const float X,
            const float Y) const {
            return ((X >= x) && (X < (x + width)) && (Y >= y) && (Y < (y + height)));
        }

        /*! Returns true if the given rect is inside the rect */
        inline bool contains(const Rect &R) const {
            return ((R.x >= x) && (R.y >= y) && ((R.x + R.width) <= (x + width)) && ((R.y + R.height) <= (y + height)));
        }

        inline Rect &operator=(const Rect &R) = default;

        inline bool operator==(const Rect &R) const {
            return ((x == R.x) && (y == R.y) && (width == R.width) && (height == R.height));
        }

        /*! Returns true if the two rects overlap */
        inline bool intersects(const Rect &R) const {
            return ((R.x < (x + width)) && ((R.x + R.width) > x) && (R.y < (y + height)) && ((R.y + R.height) > y));
        }

        /*! The rect is the result of the intersection between two rects */
        void intersect(
            const Rect &A,
            const Rect &B) {
            x = std::max(A.x, B.x);
            y = std::max(A.y, B.y);
            width = std::min(A.x + A.width, B.x + B.width) - x;
            height = std::min(A.y + A.height, B.y + B.height) - y;
        }
    };

    constexpr Rect RECT_FULLSCREEN{0.0f, 0.0f, -1.0f, -1.0f};
}
