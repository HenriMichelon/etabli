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

module etabli.term.emulator;

import std;

namespace etabli {

    constexpr char BELL{0x07};
    constexpr char BACKSPACE{0x08};
    constexpr char TABULATION{0x09};
    constexpr char LINE_FEED{0x0A};
    constexpr char VERTICAL_TAB{0x0B};
    constexpr char FORM_FEED{0x0C};
    constexpr char CARRIAGE_RETURN{0x0D};
    constexpr char ESCAPE{0x1B};
    constexpr char DELETE{0x7F};

    constexpr std::int32_t MAX_PARAMETER_VALUE{65535};

    static bool isFinalByte(const unsigned char c) { return (c >= 0x40) && (c <= 0x7E); }

    static bool isIntermediateByte(const unsigned char c) { return (c >= 0x20) && (c <= 0x2F); }

    TerminalEmulator::TerminalEmulator(const std::size_t scrollback) : maxScrollback{scrollback} {
        screen.resize(rows, makeLine());
        scrollBottom = rows - 1;
    }

    TerminalCell TerminalEmulator::blankCell() const { return {.character = U' ', .background = style.background}; }

    TerminalLine TerminalEmulator::makeLine() const { return TerminalLine(columns, blankCell()); }

    const TerminalLine &TerminalEmulator::getLine(const std::size_t index) const {
        if (index < scrollback.size()) {
            return scrollback[index];
        }
        const auto row = index - scrollback.size();
        return screen[std::min(row, screen.size() - 1)];
    }

    bool TerminalEmulator::takeBell() {
        const auto rang = bell;
        bell = false;
        return rang;
    }

    void TerminalEmulator::respond(const std::string &text) const {
        if (onResponse) {
            onResponse(text);
        }
    }

    std::int32_t TerminalEmulator::parameter(
        const std::size_t index,
        const std::int32_t fallback) const {
        if (index >= parameters.size()) {
            return fallback;
        }
        return parameters[index];
    }

    std::int32_t TerminalEmulator::parameterOrOne(const std::size_t index) const {
        const auto value = parameter(index, 0);
        return value <= 0 ? 1 : value;
    }

    void TerminalEmulator::reset() {
        scrollback.clear();
        screen.assign(rows, TerminalLine(columns, TerminalCell{}));
        savedScreen.clear();
        cursor = {};
        saved = {};
        savedOnAlternate = {};
        style = {};
        scrollTop = 0;
        scrollBottom = rows - 1;
        cursorVisible = true;
        autoWrap = true;
        wrapPending = false;
        originMode = false;
        insertMode = false;
        alternateScreen = false;
        applicationCursorKeys = false;
        bracketedPaste = false;
        mouseTrackingMode = 0;
        sgrMouseEncoding = false;
        bell = false;
        state = State::GROUND;
        parameters.clear();
        colonParameters.clear();
        intermediates.clear();
        stringBuffer.clear();
        utf8Character = 0;
        utf8Remaining = 0;
        title.clear();
    }

    void TerminalEmulator::clearDisplayAndScrollback() { eraseInDisplay(3); }

    void TerminalEmulator::resize(
        const std::size_t newColumns,
        const std::size_t newRows) {
        const auto wantedColumns = std::max(std::size_t{1}, newColumns);
        const auto wantedRows = std::max(std::size_t{1}, newRows);
        if ((wantedColumns == columns) && (wantedRows == rows)) {
            return;
        }

        columns = wantedColumns;
        constexpr auto blank = TerminalCell{};
        for (auto &line : scrollback) {
            line.resize(columns, blank);
        }
        for (auto &line : screen) {
            line.resize(columns, blank);
        }
        for (auto &line : savedScreen) {
            line.resize(columns, blank);
        }

        while (screen.size() > wantedRows) {
            if ((cursor.row > 0) && !alternateScreen) {
                scrollback.push_back(std::move(screen.front()));
                screen.erase(screen.begin());
                cursor.row--;
            } else if (cursor.row + 1 < screen.size()) {
                screen.pop_back();
            } else {
                screen.erase(screen.begin());
                if (cursor.row > 0) {
                    cursor.row--;
                }
            }
        }
        while (screen.size() < wantedRows) {
            if (!scrollback.empty() && !alternateScreen) {
                screen.insert(screen.begin(), std::move(scrollback.back()));
                scrollback.pop_back();
                cursor.row++;
            } else {
                screen.push_back(TerminalLine(columns, blank));
            }
        }
        while (savedScreen.size() > wantedRows) {
            savedScreen.pop_back();
        }
        while (!savedScreen.empty() && (savedScreen.size() < wantedRows)) {
            savedScreen.push_back(TerminalLine(columns, blank));
        }

        rows = wantedRows;
        scrollTop = 0;
        scrollBottom = rows - 1;
        cursor.row = std::min(cursor.row, rows - 1);
        cursor.column = std::min(cursor.column, columns - 1);
        wrapPending = false;
    }

    void TerminalEmulator::write(
        const char *data,
        const std::size_t size) {
        for (auto i = std::size_t{0}; i < size; i++) {
            const auto byte = static_cast<unsigned char>(data[i]);
            switch (state) {
            case State::GROUND: {
                if (utf8Remaining > 0) {
                    if ((byte & 0xC0) == 0x80) {
                        utf8Character = (utf8Character << 6) | (byte & 0x3F);
                        if (--utf8Remaining == 0) {
                            putCharacter(utf8Character);
                        }
                        continue;
                    }
                    utf8Remaining = 0;
                    putCharacter(U'\uFFFD');
                }
                if (byte < 0x20) {
                    controlCharacter(static_cast<char>(byte));
                } else if (byte < 0x80) {
                    if (byte != DELETE) {
                        putCharacter(byte);
                    }
                } else if ((byte & 0xE0) == 0xC0) {
                    utf8Character = byte & 0x1F;
                    utf8Remaining = 1;
                } else if ((byte & 0xF0) == 0xE0) {
                    utf8Character = byte & 0x0F;
                    utf8Remaining = 2;
                } else if ((byte & 0xF8) == 0xF0) {
                    utf8Character = byte & 0x07;
                    utf8Remaining = 3;
                } else {
                    putCharacter(U'\uFFFD');
                }
                break;
            }
            case State::ESCAPE: {
                switch (byte) {
                case '[':
                    parameters.clear();
                    colonParameters.clear();
                    intermediates.clear();
                    parameterStarted = false;
                    pendingColon = false;
                    privateSequence = false;
                    state = State::CSI_PARAMETERS;
                    break;
                case ']':
                    stringBuffer.clear();
                    state = State::OSC_STRING;
                    break;
                case 'P':
                case '_':
                case '^':
                case 'X':
                    stringKind = static_cast<char>(byte);
                    stringBuffer.clear();
                    state = State::STRING;
                    break;
                default:
                    if (isIntermediateByte(byte)) {
                        intermediates.assign(1, static_cast<char>(byte));
                        state = State::ESCAPE_INTERMEDIATE;
                    } else {
                        executeEscape(static_cast<char>(byte));
                        state = State::GROUND;
                    }
                    break;
                }
                break;
            }
            case State::ESCAPE_INTERMEDIATE: {
                if (!isIntermediateByte(byte)) {
                    state = State::GROUND;
                }
                break;
            }
            case State::CSI_PARAMETERS: {
                if ((byte >= '0') && (byte <= '9')) {
                    if (!parameterStarted) {
                        if (parameters.size() < MAX_PARAMETERS) {
                            parameters.push_back(0);
                            colonParameters.push_back(pendingColon);
                        }
                        parameterStarted = true;
                    }
                    if (!parameters.empty()) {
                        auto &value = parameters.back();
                        value = std::min(value * 10 + (byte - '0'), MAX_PARAMETER_VALUE);
                    }
                } else if ((byte == ';') || (byte == ':')) {
                    if (!parameterStarted && (parameters.size() < MAX_PARAMETERS)) {
                        parameters.push_back(0);
                        colonParameters.push_back(pendingColon);
                    }
                    parameterStarted = false;
                    pendingColon = byte == ':';
                } else if ((byte == '?') || (byte == '<') || (byte == '=') || (byte == '>')) {
                    privateSequence = true;
                    intermediates.assign(1, static_cast<char>(byte));
                } else if (isIntermediateByte(byte)) {
                    intermediates += static_cast<char>(byte);
                    state = State::CSI_INTERMEDIATE;
                } else if (isFinalByte(byte)) {
                    execute(static_cast<char>(byte));
                    state = State::GROUND;
                } else if (byte < 0x20) {
                    controlCharacter(static_cast<char>(byte));
                } else {
                    state = State::GROUND;
                }
                break;
            }
            case State::CSI_INTERMEDIATE: {
                if (isIntermediateByte(byte)) {
                    intermediates += static_cast<char>(byte);
                } else if (isFinalByte(byte)) {
                    execute(static_cast<char>(byte));
                    state = State::GROUND;
                } else {
                    state = State::GROUND;
                }
                break;
            }
            case State::OSC_STRING: {
                if (byte == BELL) {
                    executeOsc();
                    state = State::GROUND;
                } else if (byte == ESCAPE) {
                    stringKind = ']';
                    state = State::STRING;
                } else {
                    if (stringBuffer.size() < MAX_STRING) {
                        stringBuffer += static_cast<char>(byte);
                    }
                }
                break;
            }
            case State::STRING: {
                if (byte == ESCAPE) {
                    break;
                }
                if ((byte == '\\') || (byte == BELL)) {
                    if (stringKind == ']') {
                        executeOsc();
                    }
                    state = State::GROUND;
                } else if (stringBuffer.size() < MAX_STRING) {
                    stringBuffer += static_cast<char>(byte);
                }
                break;
            }
            }
        }
    }

    void TerminalEmulator::controlCharacter(const char character) {
        switch (character) {
        case BELL:
            bell = true;
            break;
        case BACKSPACE:
            if (cursor.column > 0) {
                cursor.column--;
            }
            wrapPending = false;
            break;
        case TABULATION:
            nextTabStop();
            break;
        case LINE_FEED:
        case VERTICAL_TAB:
        case FORM_FEED:
            lineFeed();
            break;
        case CARRIAGE_RETURN:
            carriageReturn();
            break;
        case ESCAPE:
            state = State::ESCAPE;
            break;
        default:
            break;
        }
    }

    void TerminalEmulator::putCharacter(const char32_t character) {
        if (wrapPending && autoWrap) {
            carriageReturn();
            lineFeed();
        }
        wrapPending = false;
        if (cursor.column >= columns) {
            cursor.column = columns - 1;
        }
        auto &line = screen[cursor.row];
        if (insertMode) {
            line.insert(line.begin() + static_cast<std::ptrdiff_t>(cursor.column), blankCell());
            line.resize(columns);
        }
        auto &cell = line[cursor.column];
        cell.character = character;
        cell.foreground = style.foreground;
        cell.background = style.background;
        cell.attributes = style.attributes;
        if ((cursor.column + 1) >= columns) {
            wrapPending = autoWrap;
        } else {
            cursor.column++;
        }
    }

    void TerminalEmulator::carriageReturn() {
        cursor.column = 0;
        wrapPending = false;
    }

    void TerminalEmulator::lineFeed() {
        wrapPending = false;
        if (cursor.row == scrollBottom) {
            scrollRegionUp(1);
        } else if ((cursor.row + 1) < rows) {
            cursor.row++;
        }
    }

    void TerminalEmulator::reverseIndex() {
        wrapPending = false;
        if (cursor.row == scrollTop) {
            scrollRegionDown(1);
        } else if (cursor.row > 0) {
            cursor.row--;
        }
    }

    void TerminalEmulator::nextTabStop() {
        if (columns == 0) {
            return;
        }
        const auto next = ((cursor.column / TAB_WIDTH) + 1) * TAB_WIDTH;
        cursor.column = std::min(next, columns - 1);
        wrapPending = false;
    }

    void TerminalEmulator::moveTo(
        const std::size_t row,
        const std::size_t column) {
        cursor.row = std::min(row, rows - 1);
        cursor.column = std::min(column, columns - 1);
        wrapPending = false;
    }

    void TerminalEmulator::moveBy(
        const std::int64_t rowDelta,
        const std::int64_t columnDelta) {
        const auto row = static_cast<std::int64_t>(cursor.row) + rowDelta;
        const auto column = static_cast<std::int64_t>(cursor.column) + columnDelta;
        cursor.row = static_cast<std::size_t>(std::clamp(row, std::int64_t{0}, static_cast<std::int64_t>(rows) - 1));
        cursor.column = static_cast<std::size_t>(
            std::clamp(column, std::int64_t{0}, static_cast<std::int64_t>(columns) - 1));
        wrapPending = false;
    }

    void TerminalEmulator::scrollRegionUp(const std::size_t count) {
        const auto lines = std::min(count, scrollBottom - scrollTop + 1);
        for (auto i = std::size_t{0}; i < lines; i++) {
            if ((scrollTop == 0) && !alternateScreen && (maxScrollback > 0)) {
                scrollback.push_back(std::move(screen[scrollTop]));
                while (scrollback.size() > maxScrollback) {
                    scrollback.pop_front();
                }
            }
            screen.erase(screen.begin() + static_cast<std::ptrdiff_t>(scrollTop));
            screen.insert(screen.begin() + static_cast<std::ptrdiff_t>(scrollBottom), makeLine());
        }
    }

    void TerminalEmulator::scrollRegionDown(const std::size_t count) {
        const auto lines = std::min(count, scrollBottom - scrollTop + 1);
        for (auto i = std::size_t{0}; i < lines; i++) {
            screen.erase(screen.begin() + static_cast<std::ptrdiff_t>(scrollBottom));
            screen.insert(screen.begin() + static_cast<std::ptrdiff_t>(scrollTop), makeLine());
        }
    }

    void TerminalEmulator::insertLines(const std::size_t count) {
        if ((cursor.row < scrollTop) || (cursor.row > scrollBottom)) {
            return;
        }
        const auto lines = std::min(count, scrollBottom - cursor.row + 1);
        for (auto i = std::size_t{0}; i < lines; i++) {
            screen.erase(screen.begin() + static_cast<std::ptrdiff_t>(scrollBottom));
            screen.insert(screen.begin() + static_cast<std::ptrdiff_t>(cursor.row), makeLine());
        }
        cursor.column = 0;
        wrapPending = false;
    }

    void TerminalEmulator::deleteLines(const std::size_t count) {
        if ((cursor.row < scrollTop) || (cursor.row > scrollBottom)) {
            return;
        }
        const auto lines = std::min(count, scrollBottom - cursor.row + 1);
        for (auto i = std::size_t{0}; i < lines; i++) {
            screen.erase(screen.begin() + static_cast<std::ptrdiff_t>(cursor.row));
            screen.insert(screen.begin() + static_cast<std::ptrdiff_t>(scrollBottom), makeLine());
        }
        cursor.column = 0;
        wrapPending = false;
    }

    void TerminalEmulator::insertCharacters(const std::size_t count) {
        auto &line = screen[cursor.row];
        const auto inserted = std::min(count, columns - cursor.column);
        line.insert(line.begin() + static_cast<std::ptrdiff_t>(cursor.column), inserted, blankCell());
        line.resize(columns);
        wrapPending = false;
    }

    void TerminalEmulator::deleteCharacters(const std::size_t count) {
        auto &line = screen[cursor.row];
        const auto deleted = std::min(count, columns - cursor.column);
        line.erase(
            line.begin() + static_cast<std::ptrdiff_t>(cursor.column),
            line.begin() + static_cast<std::ptrdiff_t>(cursor.column + deleted));
        line.resize(columns, blankCell());
        wrapPending = false;
    }

    void TerminalEmulator::eraseCharacters(const std::size_t count) {
        auto &line = screen[cursor.row];
        const auto erased = std::min(count, columns - cursor.column);
        std::fill_n(line.begin() + static_cast<std::ptrdiff_t>(cursor.column), erased, blankCell());
        wrapPending = false;
    }

    void TerminalEmulator::eraseInLine(const std::int32_t mode) {
        auto &line = screen[cursor.row];
        switch (mode) {
        case 1:
            std::fill_n(line.begin(), std::min(cursor.column + 1, columns), blankCell());
            break;
        case 2:
            std::ranges::fill(line, blankCell());
            break;
        default:
            std::fill(line.begin() + static_cast<std::ptrdiff_t>(cursor.column), line.end(), blankCell());
            break;
        }
        wrapPending = false;
    }

    void TerminalEmulator::eraseInDisplay(const std::int32_t mode) {
        switch (mode) {
        case 1:
            for (auto row = std::size_t{0}; row < cursor.row; row++) {
                std::ranges::fill(screen[row], blankCell());
            }
            eraseInLine(1);
            break;
        case 2:
        case 3:
            for (auto &line : screen) {
                std::fill(line.begin(), line.end(), blankCell());
            }
            if (mode == 3) {
                scrollback.clear();
            }
            break;
        default:
            eraseInLine(0);
            for (auto row = cursor.row + 1; row < rows; row++) {
                std::ranges::fill(screen[row], blankCell());
            }
            break;
        }
        wrapPending = false;
    }

    void TerminalEmulator::resetStyle() {
        style.foreground = {};
        style.background = {};
        style.attributes = TERM_ATTRIBUTE_NONE;
    }

    void TerminalEmulator::selectGraphicRendition() {
        if (parameters.empty()) {
            resetStyle();
            return;
        }
        for (auto i = std::size_t{0}; i < parameters.size(); i++) {
            const auto code = parameters[i];
            const auto extendedColor = [&](TerminalColor &color) {
                const auto kind = parameter(i + 1, 0);
                if (kind == 5) {
                    color = {
                        .kind = TerminalColor::Kind::INDEXED,
                        .index = static_cast<std::uint8_t>(std::clamp(parameter(i + 2, 0), 0, 255))};
                    i += 2;
                } else if (kind == 2) {
                    auto first = i + 2;
                    const auto colonForm = ((i + 1) < colonParameters.size()) && colonParameters[i + 1];
                    if (colonForm && ((i + 5) < parameters.size())) {
                        first++;
                    }
                    color = {
                        .kind = TerminalColor::Kind::RGB,
                        .red = static_cast<std::uint8_t>(std::clamp(parameter(first, 0), 0, 255)),
                        .green = static_cast<std::uint8_t>(std::clamp(parameter(first + 1, 0), 0, 255)),
                        .blue = static_cast<std::uint8_t>(std::clamp(parameter(first + 2, 0), 0, 255))};
                    i = first + 2;
                } else {
                    i++;
                }
            };
            switch (code) {
            case 0:
                resetStyle();
                break;
            case 1:
                style.attributes |= TERM_ATTRIBUTE_BOLD;
                break;
            case 2:
                style.attributes |= TERM_ATTRIBUTE_DIM;
                break;
            case 3:
                style.attributes |= TERM_ATTRIBUTE_ITALIC;
                break;
            case 4:
                style.attributes |= TERM_ATTRIBUTE_UNDERLINE;
                break;
            case 7:
                style.attributes |= TERM_ATTRIBUTE_INVERSE;
                break;
            case 8:
                style.attributes |= TERM_ATTRIBUTE_HIDDEN;
                break;
            case 9:
                style.attributes |= TERM_ATTRIBUTE_STRIKE;
                break;
            case 21:
            case 22:
                style.attributes &= ~(TERM_ATTRIBUTE_BOLD | TERM_ATTRIBUTE_DIM);
                break;
            case 23:
                style.attributes &= ~TERM_ATTRIBUTE_ITALIC;
                break;
            case 24:
                style.attributes &= ~TERM_ATTRIBUTE_UNDERLINE;
                break;
            case 27:
                style.attributes &= ~TERM_ATTRIBUTE_INVERSE;
                break;
            case 28:
                style.attributes &= ~TERM_ATTRIBUTE_HIDDEN;
                break;
            case 29:
                style.attributes &= ~TERM_ATTRIBUTE_STRIKE;
                break;
            case 38:
                extendedColor(style.foreground);
                break;
            case 39:
                style.foreground = {};
                break;
            case 48:
                extendedColor(style.background);
                break;
            case 49:
                style.background = {};
                break;
            default:
                if ((code >= 30) && (code <= 37)) {
                    style.foreground = {
                        .kind = TerminalColor::Kind::INDEXED,
                        .index = static_cast<std::uint8_t>(code - 30)};
                } else if ((code >= 40) && (code <= 47)) {
                    style.background = {
                        .kind = TerminalColor::Kind::INDEXED,
                        .index = static_cast<std::uint8_t>(code - 40)};
                } else if ((code >= 90) && (code <= 97)) {
                    style.foreground = {
                        .kind = TerminalColor::Kind::INDEXED,
                        .index = static_cast<std::uint8_t>(code - 90 + 8)};
                } else if ((code >= 100) && (code <= 107)) {
                    style.background = {
                        .kind = TerminalColor::Kind::INDEXED,
                        .index = static_cast<std::uint8_t>(code - 100 + 8)};
                }
                break;
            }
        }
    }

    void TerminalEmulator::setMode(const bool enabled) {
        for (const auto code : parameters) {
            if (code == 4) {
                insertMode = enabled;
            }
        }
    }

    void TerminalEmulator::setPrivateMode(const bool enabled) {
        for (const auto code : parameters) {
            switch (code) {
            case 1:
                applicationCursorKeys = enabled;
                break;
            case 6:
                originMode = enabled;
                moveTo(enabled ? scrollTop : 0, 0);
                break;
            case 7:
                autoWrap = enabled;
                break;
            case 25:
                cursorVisible = enabled;
                break;
            case 1000:
            case 1002:
            case 1003:
                if (enabled) {
                    mouseTrackingMode = code;
                } else if (mouseTrackingMode == code) {
                    mouseTrackingMode = 0;
                }
                break;
            case 1006:
                sgrMouseEncoding = enabled;
                break;
            case 47:
            case 1047:
                useAlternateScreen(enabled, enabled);
                break;
            case 1048:
                if (enabled) {
                    saveCursor();
                } else {
                    restoreCursor();
                }
                break;
            case 1049:
                if (enabled) {
                    savedOnAlternate = {cursor, style, originMode};
                    useAlternateScreen(true, true);
                } else {
                    useAlternateScreen(false, false);
                    cursor = savedOnAlternate.cursor;
                    style = savedOnAlternate.style;
                    originMode = savedOnAlternate.originMode;
                    cursor.row = std::min(cursor.row, rows - 1);
                    cursor.column = std::min(cursor.column, columns - 1);
                }
                break;
            case 2004:
                bracketedPaste = enabled;
                break;
            default:
                break;
            }
        }
    }

    void TerminalEmulator::useAlternateScreen(
        const bool use,
        const bool clear) {
        if (use == alternateScreen) {
            if (use && clear) {
                eraseInDisplay(2);
            }
            return;
        }
        if (use) {
            savedScreen = std::move(screen);
            screen.assign(rows, TerminalLine(columns, TerminalCell{}));
            alternateScreen = true;
            if (clear) {
                eraseInDisplay(2);
            }
        } else {
            screen = std::move(savedScreen);
            savedScreen.clear();
            if (screen.size() != rows) {
                screen.resize(rows, TerminalLine(columns, TerminalCell{}));
            }
            for (auto &line : screen) {
                line.resize(columns, TerminalCell{});
            }
            alternateScreen = false;
        }
        scrollTop = 0;
        scrollBottom = rows - 1;
        wrapPending = false;
    }

    void TerminalEmulator::saveCursor() { saved = {cursor, style, originMode}; }

    void TerminalEmulator::restoreCursor() {
        cursor = saved.cursor;
        style = saved.style;
        originMode = saved.originMode;
        cursor.row = std::min(cursor.row, rows - 1);
        cursor.column = std::min(cursor.column, columns - 1);
        wrapPending = false;
    }

    void TerminalEmulator::report(const std::int32_t mode) const {
        switch (mode) {
        case 5:
            respond("\x1b[0n");
            break;
        case 6: {
            const auto row = cursor.row - topMargin() + 1;
            const auto column = cursor.column + 1;
            respond(std::format("\x1b[{};{}R", row, column));
            break;
        }
        default:
            break;
        }
    }

    void TerminalEmulator::executeEscape(const char final) {
        switch (final) {
        case 'D':
            lineFeed();
            break;
        case 'E':
            carriageReturn();
            lineFeed();
            break;
        case 'M':
            reverseIndex();
            break;
        case '7':
            saveCursor();
            break;
        case '8':
            restoreCursor();
            break;
        case 'c':
            reset();
            break;
        default:
            break;
        }
    }

    void TerminalEmulator::executeOsc() {
        const auto separator = stringBuffer.find(';');
        if (separator == std::string::npos) {
            return;
        }
        const auto command = stringBuffer.substr(0, separator);
        if ((command == "0") || (command == "2")) {
            title = stringBuffer.substr(separator + 1);
        }
    }

    void TerminalEmulator::execute(const char final) {
        const auto isPrivate = privateSequence && (intermediates == "?");
        switch (final) {
        case '@':
            insertCharacters(static_cast<std::size_t>(parameterOrOne(0)));
            break;
        case 'A':
            moveBy(-parameterOrOne(0), 0);
            break;
        case 'B':
            moveBy(parameterOrOne(0), 0);
            break;
        case 'C':
            moveBy(0, parameterOrOne(0));
            break;
        case 'D':
            moveBy(0, -parameterOrOne(0));
            break;
        case 'E':
            moveBy(parameterOrOne(0), 0);
            cursor.column = 0;
            break;
        case 'F':
            moveBy(-parameterOrOne(0), 0);
            cursor.column = 0;
            break;
        case 'G':
        case '`':
            moveTo(cursor.row, static_cast<std::size_t>(parameterOrOne(0) - 1));
            break;
        case 'H':
        case 'f': {
            const auto row = static_cast<std::size_t>(parameterOrOne(0) - 1) + topMargin();
            const auto column = static_cast<std::size_t>(parameterOrOne(1) - 1);
            moveTo(std::min(row, bottomMargin()), column);
            break;
        }
        case 'I':
            for (auto i = 0; i < parameterOrOne(0); i++) {
                nextTabStop();
            }
            break;
        case 'J':
            eraseInDisplay(parameter(0, 0));
            break;
        case 'K':
            eraseInLine(parameter(0, 0));
            break;
        case 'L':
            insertLines(static_cast<std::size_t>(parameterOrOne(0)));
            break;
        case 'M':
            deleteLines(static_cast<std::size_t>(parameterOrOne(0)));
            break;
        case 'P':
            deleteCharacters(static_cast<std::size_t>(parameterOrOne(0)));
            break;
        case 'S':
            scrollRegionUp(static_cast<std::size_t>(parameterOrOne(0)));
            break;
        case 'T':
            scrollRegionDown(static_cast<std::size_t>(parameterOrOne(0)));
            break;
        case 'X':
            eraseCharacters(static_cast<std::size_t>(parameterOrOne(0)));
            break;
        case 'Z':
            for (auto i = 0; i < parameterOrOne(0); i++) {
                cursor.column = cursor.column == 0 ? 0 : ((cursor.column - 1) / TAB_WIDTH) * TAB_WIDTH;
            }
            wrapPending = false;
            break;
        case 'd':
            moveTo(static_cast<std::size_t>(parameterOrOne(0) - 1), cursor.column);
            break;
        case 'h':
            isPrivate ? setPrivateMode(true) : setMode(true);
            break;
        case 'l':
            isPrivate ? setPrivateMode(false) : setMode(false);
            break;
        case 'm':
            selectGraphicRendition();
            break;
        case 'n':
            if (!privateSequence) {
                report(parameter(0, 0));
            }
            break;
        case 'r': {
            const auto top = static_cast<std::size_t>(parameterOrOne(0) - 1);
            const auto bottom = parameters.size() > 1 ? static_cast<std::size_t>(parameterOrOne(1) - 1) : rows - 1;
            if (top < bottom) {
                scrollTop = std::min(top, rows - 1);
                scrollBottom = std::min(bottom, rows - 1);
                moveTo(topMargin(), 0);
            }
            break;
        }
        case 's':
            saveCursor();
            break;
        case 'u':
            restoreCursor();
            break;
        case 'c':
            if (intermediates == ">") {
                respond("\x1b[>0;10;1c");
            } else if (!privateSequence) {
                respond("\x1b[?1;2c");
            }
            break;
        default:
            break;
        }
    }

}
