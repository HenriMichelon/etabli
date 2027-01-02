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

export module etabli.ui.rich_text_area;

import std;
import etabli.context;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.resources.font;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.scroll_bar;

export namespace etabli::ui {

    /**
     * %A read-only area displaying word-wrapped text marked up with BBCode.
     *
     * Supported tags : `[b]`, `[i]`, `[u]`, `[s]`, `[color=...]`, `[size=n]`,
     * `[url=target]`, `[code]`, `[left]`, `[center]`, `[right]`, `[br]`
     */
    class RichTextArea : public Widget {
    public:
        //! Applied to every color read from the markup
        using ColorConverter = std::function<Color(const Color &color)>;

        //! Value of a `[size]` tag displaying the text at the size of the widget
        static constexpr float SIZE_REFERENCE{100.0f};
        //! Smallest & largest size a `[size]` tag can ask for.
        static constexpr float MIN_SIZE_FACTOR{0.25f};
        static constexpr float MAX_SIZE_FACTOR{4.0f};
        //! Used to emulate bold
        static constexpr float BOLD_THRESHOLD_DELTA{0.10f};
        //! Used to emulate bold
        static constexpr float MIN_BOLD_THRESHOLD{0.05f};
        //! Vertical space added between two lines of text
        static constexpr float LINE_SPACING{2.0f};
        //! Thickness of the lines drawn by `[u]` and `[s]`
        static constexpr float DECORATION_THICKNESS{1.0f};
        //! Height of the `[u]` line above the bottom of the text
        static constexpr float UNDERLINE_POSITION{0.12f};
        //! Height of the `[s]` line above the bottom of the text
        static constexpr float STRIKE_POSITION{0.42f};
        //! Part of the height of a line of text scrolled by one notch of the mouse wheel
        static constexpr float WHEEL_STEP{0.5f};

        //! Horizontal placement of a line
        enum class Align { LEFT, CENTER, RIGHT, START };

        /**
         * %A piece of a line of text drawn in one call
         */
        struct Chunk {
            std::string text;
            std::shared_ptr<Font> font;
            Color color{0.0f};
            float fontScale{1.0f};
            float x{0.0f};
            float width{0.0f};
            float height{0.0f};
            bool underline{false};
            bool strike{false};
            std::string link;
            TextDirection direction{TextDirection::AUTO};
        };

        /**
         * %A line of text
         */
        struct Line {
            std::vector<Chunk> chunks;
            float top{0.0f};
            float width{0.0f};
            float height{0.0f};
            Align align{Align::START};
            std::size_t logicalLine{};
        };

        RichTextArea(const std::string &bbcode = "");

        /**
         * Sets the text to display.
         */
        void setText(const std::string &bbcode);

        void setSelectableText(
            const std::string &bbcode,
            std::vector<std::size_t> lineIds);

        const auto &getSelectedLineIds() const { return selectedLineIds; }

        bool isLineSelected(std::size_t logicalLine) const;

        /**
         * Returns the text.
         */
        const auto &getText() const { return bbcode; }

        /**
         * Sets the color of the text outside of any `[color]` tag.
         */
        void setTextColor(const Color &color);

        /**
         * Returns the color of the text outside of any `[color]` tag.
         */
        auto getTextColor() const { return textColor; }

        /**
         * Sets the color of the `[url]` links.
         */
        void setLinkColor(const Color &color);

        /**
         * Sets the color of the `[code]` text.
         */
        void setCodeColor(const Color &color);

        /**
         * Sets the conversion applied to every color read from the markup.
         */
        void setColorConverter(const ColorConverter &converter);

        /**
         * Gives the faces used by `[b]`, `[i]` & `[code]`.
         */
        void setFonts(
            const std::shared_ptr<Font> &bold,
            const std::shared_ptr<Font> &italic = nullptr,
            const std::shared_ptr<Font> &boldItalic = nullptr,
            const std::shared_ptr<Font> &mono = nullptr);

        /**
         * Returns the lines of text
         */
        const auto &getLines() const { return lines; }

        /**
         * Returns the total height of the text
         */
        auto getContentHeight() const { return contentHeight; }

        /**
         * Returns the height of the text hidden above the top of the client area.
         */
        float getScrollOffset() const;

        /**
         * Returns the area the text is laid out & drawn in scroll bar excluded.
         */
        Rect getClientRect() const;

        /**
         * Returns the vertical scroll bar.
         */
        auto getVScrollBar() const { return vscroll; }

        /**
         * Sets the UI resources of the scroll bar.
         */
        void setResources(const std::string &resScroll);

        void useExternalScrollBar(const std::shared_ptr<VScrollBar> &scrollBar);

        static void appendLiteral(
            std::string &output,
            std::string_view text);

        /**
         * Scrolls to the first line of the text.
         */
        void scrollToTop() const;

        /**
         * Scrolls to the last line of the text.
         */
        void scrollToBottom() const;

        void setSize(
            float width,
            float height) override;

        void setFontScale(float fontScale) override;

        void eventAttach() override;

        void eventAspectRatioChanged() override;

        void onResize() override;

        bool onMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool onMouseUp(
            MouseButton button,
            float x,
            float y) override;

    private:
        struct SpanStyle {
            bool bold{false};
            bool italic{false};
            bool underline{false};
            bool strike{false};
            bool code{false};
            bool link{false};
            std::string target;
            bool colored{false};
            Color color{0.0f};
            float sizeFactor{1.0f};
            Align align{Align::START};

            bool operator==(const SpanStyle &other) const;
        };

        struct Span {
            std::string text;
            SpanStyle style;
            bool lineBreak{false};
        };

        std::string bbcode;
        std::vector<std::size_t> lineIds;
        std::set<std::size_t> selectedLineIds;
        std::optional<std::size_t> selectionAnchor;
        std::vector<Line> lines;
        float contentHeight{0.0f};
        float layoutWidth{-1.0f};
        TextDirection textLayoutDirection{TextDirection::AUTO};
        Color textColor{0, 0, 0, 0};
        Color linkColor{0, 0, 0, 0};
        Color codeColor{0, 0, 0, 0};
        ColorConverter colorConverter;
        std::shared_ptr<Font> boldFont;
        std::shared_ptr<Font> italicFont;
        std::shared_ptr<Font> boldItalicFont;
        std::shared_ptr<Font> monoFont;
        std::shared_ptr<Font> emulatedBoldFont;
        std::shared_ptr<VScrollBar> vscroll;
        bool externalScrollBar{};

        static std::vector<Span> parse(const std::string &bbcode);

        static bool applyTag(
            const std::string &name,
            const std::string &value,
            SpanStyle &style);

        static bool parseColor(
            const std::string &value,
            Color &color);

        static bool namedColor(
            const std::string &name,
            Color &color);

        static std::vector<std::string> split(const std::string &text);

        static std::size_t nextCharacter(
            const std::string &text,
            std::size_t position);

        void layout();

        void bindScrollBar(const std::shared_ptr<VScrollBar> &scrollBar);
        void updateScrollBar() const;

        float measure(
            const std::string &text,
            const SpanStyle &style);

        float heightOf(const SpanStyle &style);

        std::shared_ptr<Font> fontFor(const SpanStyle &style);

        float scaleFor(const SpanStyle &style) const;

        Color colorFor(const SpanStyle &style) const;

        bool scrollWithWheel(
            MouseButton button,
            float x,
            float y,
            float notches) const;

        bool clickLink(
            float x,
            float y) const;

        void selectLine(
            float y,
            bool control,
            bool shift);
    };

}
