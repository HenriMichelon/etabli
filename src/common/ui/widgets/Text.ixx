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

export module etabli.ui.text;

import etabli.context;
import etabli.geometry_2d;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * A widget to display a line of text.
     */
    class Text : public Widget {
    public:
        /**
         * Constructor.
         * @param text Initial text to display.
         */
        Text(const std::string &text = "");

        /**
         * Returns the displayed text.
         */
        const auto &getText() const { return text; }

        /**
         * Sets the text to display.
         */
        void setText(
            const std::string &text,
            bool resizeToFit = true);

        /**
         * Sets the text color.
         */
        void setTextColor(const Color &c);

        void setColorRole(const std::string &role);

        const auto &getColorRole() const { return colorRole; }

        /**
         * Returns the text color.
         */
        auto getTextColor() const { return textColor; }
        bool hasCustomTextColor() const { return customTextColor; }

        /**
         * Sets the font scale.
         */
        void setFontScale(float scale) override;

        /**
         * Returns the size for the text.
         * @param width Output width.
         * @param height Output height.
         */
        void getSize(
            float &width,
            float &height) const;

        /**
         * Resizes the widget and updates the text layout.
         */
        void setSize(
            float width,
            float height) override;

        void eventAttach() override;

        void eventAspectRatioChanged() override;

    private:
        std::string text;
        std::string colorRole;
        Color textColor{0, 0, 0, 0};
        bool customTextColor{false};
    };
}
