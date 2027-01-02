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

export module etabli.ui.core:style;

import :fwd;
import :widget;

import std;
import etabli.context;
import etabli.geometry_2d;
import etabli.resources.font;
import etabli.renderers.vector_2d;
import etabli.ui.uiresource;

export namespace etabli::ui {

    enum class SystemTheme { UNKNOWN, LIGHT, DARK };

    /**
     * UI Widget drawing style base class.
     */
    class Style : public std::enable_shared_from_this<Style> {
    public:
        //! Default UI style
        static constexpr char DEFAULT_STYLE[]{"material"};
        //! Default size of the scroll bars
        static constexpr float DEFAULT_SCROLL_BAR_SIZE{18.0f};
        //! Default size of the radio buttons
        static constexpr float DEFAULT_RADIO_BUTTON_SIZE{16.0f};
        //! Default size of the check boxes
        static constexpr float DEFAULT_CHECK_BOX_SIZE{16.0f};
        //! Default width of a tree view indentation level
        static constexpr float DEFAULT_TREE_INDENT_SIZE{12.0f};
        //! Default width of a table sort direction indicator
        static constexpr float DEFAULT_SORT_ARROW_SIZE{8.0f};
        //! Default size of the knobs
        static constexpr float DEFAULT_KNOB_SIZE{48.0f};

        /**
         * Default palette shared by the built-in styles
         */
        static inline const Color DEFAULT_SURFACE{
            0.032946f, 0.048565f, 0.089961f, 1.0f}; //!< #2B364C, background of the widgets
        static inline const Color DEFAULT_SURFACE_HIGH{
            0.045479f, 0.065671f, 0.118471f, 1.0f}; //!< #344058, background of the containers & of the raised widgets
        static inline const Color DEFAULT_SHADOW_DARK{
            0.017727f, 0.026923f, 0.051762f, 1.0f}; //!< #1D2638, dark part of the relief
        static inline const Color DEFAULT_SHADOW_LIGHT{
            0.131621f, 0.185289f, 0.318911f, 1.0f};                           //!< #5D6F92, bright part of the relief
        static inline const Color DEFAULT_CHECK_MARK{1.0f, 1.0f, 1.0f, 1.0f}; //!< #FFFFFF, checkbox tick
        static inline const Color DEFAULT_CLOSE_MARK{1.0f, 1.0f, 1.0f, 1.0f}; //!< #FFFFFF, close cross
        static inline const Color DEFAULT_BUTTON{
            0.065671f, 0.098990f, 0.191872f, 1.0f}; //!< #405071, background of the buttons
        static inline const Color DEFAULT_OUTLINE{
            0.142686f, 0.198581f, 0.336712f, 1.0f}; //!< #617396, outlines & separators
        static inline const Color DEFAULT_SELECTED{
            0.123640f, 0.191872f, 0.364405f, 1.0f}; //!< #5A719C, selected & pointed items
        static inline const Color DEFAULT_TREE_LINES{
            0.166288f, 0.230337f, 0.383532f, 1.0f}; //!< #697CA0, branches of the tree views
        static inline const Color DEFAULT_TEXT{0.803252f, 0.859814f, 0.938506f, 1.0f};   //!< #E6EDF7, texts
        static inline const Color DEFAULT_ACCENT{0.478992f, 0.629753f, 0.918480f, 1.0f}; //!< #B2CCF5, accented parts
        static inline const Color DEFAULT_ON_ACCENT{
            0.017727f, 0.026923f, 0.051762f, 1.0f}; //!< #1D2638, drawn over the accent

        virtual ~Style() = default;

        static SystemTheme getSystemTheme();

        /**
         * Creates one of the built-in styles.
         */
        static std::shared_ptr<Style> create(const std::string &name = DEFAULT_STYLE);

        /**
         * Create a resource from a resources description string.
         * @param widget Widget to associate resources with.
         * @param resources String describing the resources.
         */
        virtual void addResource(
            Widget &widget,
            const std::string &resources) = 0;

        //! Whether the style draws a hover state for this widget.
        virtual bool tracksMouseHover(const Widget &) const { return false; }

        /**
         * Sets a style-specific option.
         */
        virtual void setOption(
            const std::string &name,
            const std::string &value);

        /**
         * Returns a style-specific option value.
         */
        std::string getOption(const std::string &name) const;

        /**
         * Draws a widget.
         * @param widget Widget to draw.
         * @param resources Resources used for drawing this widget.
         * @param render The 2D renderer.
         * @param when True = before drawing children, False = after.
         */
        virtual void draw(
            const Widget &widget,
            UIResource &resources,
            Vector2DRenderer &render,
            bool when) const = 0;

        /**
         * Adjusts a widget size to style specific constraints.
         * @param widget The widget being resized.
         * @param rect The rectangle to adjust.
         * @param resources The widget's UI resources.
         */
        virtual void resize(
            Widget &widget,
            Rect &rect,
            UIResource &resources) = 0;

        /**
         * Returns the default color of the texts.
         */
        const Color &getTextColor() const { return textColor; }

        void setCursorSet(std::string name) { cursorSet = std::move(name); }
        const std::string &getCursorSet() const { return cursorSet; }

    protected:
        Color focus{};                           // Selection background
        Color selected{};                        // Selected text background
        Color highlight{};                       // Pointed item background
        Color cursor{};                          // Text edition caret
        Color shadowDark{};                      // Dark part of the relief, disabled widgets
        Color shadowBright{};                    // Bright part of the relief, disabled texts
        Color fgUp{};                            // Widget background
        Color fgDown{};                          // Sunken widget background, marks
        Color checkMarkColor{};                  // Checkbox tick
        Color button{};                          // Button background
        Color treeLines{};                       // Tree view branches
        Color gridLines{};                       // Grid cells borders
        Color textColor{1.0f, 1.0f, 1.0f, 1.0f}; // Default text color

        float scrollBarSize{DEFAULT_SCROLL_BAR_SIZE};
        float radioButtonSize{DEFAULT_RADIO_BUTTON_SIZE};
        float checkBoxSize{DEFAULT_CHECK_BOX_SIZE};
        float treeIndentSize{DEFAULT_TREE_INDENT_SIZE};
        float sortArrowSize{DEFAULT_SORT_ARROW_SIZE};
        float knobSize{DEFAULT_KNOB_SIZE};

        virtual void init() {}

        virtual void updateOptions();

        virtual void updateColorOptions();

        void updateSizeOptions();

        Color extractColor(
            const std::string &option,
            float r,
            float g,
            float b,
            float a = 1.0f) const;

        Color extractColor(
            const std::string &option,
            const Color &defaultColor) const;

        float extractSize(
            const std::string &option,
            float defaultSize) const;

        static float squareWidth(
            const Widget &widget,
            float size);

    private:
        class StyleOption {
        public:
            std::string name;
            std::string value;
            StyleOption(const std::string &name) : name{name} {}
        };

        std::list<std::shared_ptr<StyleOption>> options;
        std::string cursorSet;
    };
}
