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

export module etabli.edit.term.emulator;

import std;

export namespace etabli::edit {

    struct TerminalColor {
        enum class Kind : std::uint8_t {
            DEFAULT,
            INDEXED,
            RGB,
        };

        Kind kind{Kind::DEFAULT};
        std::uint8_t index{0};
        std::uint8_t red{0};
        std::uint8_t green{0};
        std::uint8_t blue{0};

        bool operator==(const TerminalColor &other) const = default;
    };

    enum TerminalAttribute : std::uint8_t {
        TERM_ATTRIBUTE_NONE = 0,
        TERM_ATTRIBUTE_BOLD = 1 << 0,
        TERM_ATTRIBUTE_DIM = 1 << 1,
        TERM_ATTRIBUTE_ITALIC = 1 << 2,
        TERM_ATTRIBUTE_UNDERLINE = 1 << 3,
        TERM_ATTRIBUTE_INVERSE = 1 << 4,
        TERM_ATTRIBUTE_HIDDEN = 1 << 5,
        TERM_ATTRIBUTE_STRIKE = 1 << 6,
    };

    struct TerminalCell {
        char32_t character{U' '};
        TerminalColor foreground{};
        TerminalColor background{};
        std::uint8_t attributes{TERM_ATTRIBUTE_NONE};

        bool sameStyle(const TerminalCell &other) const {
            return (foreground == other.foreground) && (background == other.background) &&
                   (attributes == other.attributes);
        }
    };

    using TerminalLine = std::vector<TerminalCell>;

    class TerminalEmulator {
    public:
        using ResponseCallback = std::function<void(const std::string &response)>;

        static constexpr std::size_t DEFAULT_COLUMNS{80};
        static constexpr std::size_t DEFAULT_ROWS{24};
        static constexpr std::size_t DEFAULT_SCROLLBACK{5000};
        static constexpr std::size_t TAB_WIDTH{8};

        TerminalEmulator(std::size_t scrollback = DEFAULT_SCROLLBACK);

        void write(
            const char *data,
            std::size_t size);

        void write(const std::string &text) { write(text.data(), text.size()); }

        void resize(
            std::size_t columns,
            std::size_t rows);

        void reset();

        void clearDisplayAndScrollback();

        auto getColumns() const { return columns; }

        auto getRows() const { return rows; }

        auto getScrollbackLines() const { return scrollback.size(); }

        std::size_t getTotalLines() const { return scrollback.size() + screen.size(); }

        const TerminalLine &getLine(std::size_t index) const;

        std::size_t getCursorLine() const { return scrollback.size() + cursor.row; }

        auto getCursorColumn() const { return cursor.column; }

        auto isCursorVisible() const { return cursorVisible; }

        auto isAlternateScreen() const { return alternateScreen; }

        auto isApplicationCursorKeys() const { return applicationCursorKeys; }

        auto isBracketedPaste() const { return bracketedPaste; }

        auto isMouseTracking() const { return mouseTrackingMode != 0; }

        auto isMouseHoverTracking() const { return mouseTrackingMode == 1003; }

        auto isSgrMouseEncoding() const { return sgrMouseEncoding; }

        const auto &getTitle() const { return title; }

        void setOnResponse(const ResponseCallback &callback) { onResponse = callback; }

        bool takeBell();

    private:
        enum class State {
            GROUND,
            ESCAPE,
            ESCAPE_INTERMEDIATE,
            CSI_PARAMETERS,
            CSI_INTERMEDIATE,
            OSC_STRING,
            STRING,
        };

        struct Cursor {
            std::size_t row{0};
            std::size_t column{0};
        };

        struct SavedCursor {
            Cursor cursor{};
            TerminalCell style{};
            bool originMode{false};
        };

        static constexpr std::size_t MAX_PARAMETERS{32};
        static constexpr std::size_t MAX_STRING{4096};

        std::size_t columns{DEFAULT_COLUMNS};
        std::size_t rows{DEFAULT_ROWS};
        std::size_t maxScrollback{DEFAULT_SCROLLBACK};

        std::deque<TerminalLine> scrollback;
        std::vector<TerminalLine> screen;
        std::vector<TerminalLine> savedScreen;

        Cursor cursor{};
        SavedCursor saved{};
        SavedCursor savedOnAlternate{};
        TerminalCell style{};

        std::size_t scrollTop{0};
        std::size_t scrollBottom{DEFAULT_ROWS - 1};

        bool cursorVisible{true};
        bool autoWrap{true};
        bool wrapPending{false};
        bool originMode{false};
        bool insertMode{false};
        bool alternateScreen{false};
        bool applicationCursorKeys{false};
        bool bracketedPaste{false};
        std::int32_t mouseTrackingMode{0};
        bool sgrMouseEncoding{false};
        bool bell{false};
        std::string title;

        State state{State::GROUND};
        std::vector<std::int32_t> parameters;
        std::vector<bool> colonParameters;
        bool parameterStarted{false};
        bool pendingColon{false};
        bool privateSequence{false};
        std::string intermediates;
        std::string stringBuffer;
        char stringKind{0};

        char32_t utf8Character{0};
        std::uint32_t utf8Remaining{0};

        ResponseCallback onResponse;

        TerminalLine makeLine() const;

        TerminalCell blankCell() const;

        void putCharacter(char32_t character);

        void controlCharacter(char character);

        void execute(char final);

        void executeEscape(char final);

        void executeOsc();

        void carriageReturn();

        void lineFeed();

        void reverseIndex();

        void nextTabStop();

        void moveTo(
            std::size_t row,
            std::size_t column);

        void moveBy(
            std::int64_t rowDelta,
            std::int64_t columnDelta);

        void scrollRegionUp(std::size_t count);

        void scrollRegionDown(std::size_t count);

        void insertLines(std::size_t count);

        void deleteLines(std::size_t count);

        void insertCharacters(std::size_t count);

        void deleteCharacters(std::size_t count);

        void eraseCharacters(std::size_t count);

        void eraseInLine(std::int32_t mode);

        void eraseInDisplay(std::int32_t mode);

        void selectGraphicRendition();

        void setMode(bool enabled);

        void setPrivateMode(bool enabled);

        void useAlternateScreen(
            bool use,
            bool clear);

        void report(std::int32_t mode) const;

        void saveCursor();

        void restoreCursor();

        void resetStyle();

        void respond(const std::string &text) const;

        std::int32_t parameter(
            std::size_t index,
            std::int32_t fallback = 0) const;

        std::int32_t parameterOrOne(std::size_t index) const;

        std::size_t topMargin() const { return originMode ? scrollTop : 0; }

        std::size_t bottomMargin() const { return originMode ? scrollBottom : rows - 1; }
    };

}
