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

export module etabli.ui.alignment;

export namespace etabli::ui {

    /**
     * Widget placement enumeration (relative to the parent widget).
     */
    enum class Alignment {
        NONE,             //! No alignment
        FILL,             //! The child widget is centered and resized to the parent content size
        CENTER,           //! The child widget is centered (and take all the parent content size)
        HCENTER,          //! The child widget is horizontally centered
        VCENTER,          //! The child widget is vertically centered
        TOP,              //! The children are stacked on the top
        BOTTOM,           //! The children are stacked on the bottom
        LEFT,             //! The children are stacked on the left
        RIGHT,            //! The children are stacked on the right
        TOPCENTER,        //! The children are stacked on the top and horizontally centered
        BOTTOMCENTER,     //! The children are stacked on the bottom and horizontally centered
        LEFTCENTER,       //! The children are stacked on the left and vertically centered
        RIGHTCENTER,      //! The children are stacked on the right and vertically centered
        TOPLEFT,          //! The children are stacked on the top and left aligned
        BOTTOMLEFT,       //! The children are stacked on the bottom and left aligned
        BOTTOMRIGHT,      //! The children are stacked on the bottom and right aligned
        TOPRIGHT,         //! The children are stacked on the top and right aligned
        LEFTTOP,          //! The children are stacked on the left then on the top
        LEFTBOTTOM,       //! The children are stacked on the left then on the bottom
        RIGHTBOTTOM,      //! The children are stacked on the right then on the bottom
        RIGHTTOP,         //! The children are stacked on the right then on the top
        CORNERTOPLEFT,    //! Stacked at top-left corner
        CORNERTOPRIGHT,   //! Stacked at top-right corner
        CORNERBOTTOMLEFT, //! Stacked at bottom-left corner
        CORNERBOTTOMRIGHT //! Stacked at bottom-right corner
    };

}