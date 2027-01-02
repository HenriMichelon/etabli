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

export module etabli.ui.style_resource;

import std;
import etabli.geometry_2d;
import etabli.types;

import etabli.ui.uiresource;

export namespace etabli::ui {

    /**
     * UI resources shared by all the built-in vector styles.
     */
    class StyleResource : public UIResource {
    public:
        /**
         * Style appearance options.
         */
        enum Style {
            FLAT,   //! Flat appearance
            RAISED, //! Raised (3D border, elevated container) appearance
            LOWERED //! Lowered (3D border, outlined container) appearance
        };

        Style style{RAISED};     //! Current style appearance
        float width{0};          //! Requested width
        float height{0};         //! Requested height
        bool customColor{false}; //! Whether a custom color is used
        Color color{0.0f};       //! Custom color value

        /**
         * Constructor.
         * @param resource Resource description string made of `;`-separated
         *        "key=value" pairs, in any order. Supported keys:
         *        - width=<float>
         *        - height=<float>
         *        - style=FLAT|RAISED|LOWERED
         *        - color=<r>,<g>,<b>,<a> (comma-separated floats)
         *        Example: "style=RAISED;width=100;color=1,0,0,1".
         */
        StyleResource(const std::string &resource);

    private:
        void splitResString(const std::string &resource);
    };
}
