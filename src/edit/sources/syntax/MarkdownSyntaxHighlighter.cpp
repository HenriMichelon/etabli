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

module etabli.edit.sources.syntax_markdown;

namespace etabli::edit {

    namespace {

        constexpr auto HTML_COMMENT_OPEN{std::string_view{"<!--"}};
        constexpr auto HTML_COMMENT_CLOSE{std::string_view{"-->"}};

        bool isSpace(const char c) { return (c == ' ') || (c == '\t'); }

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

        bool isWordChar(const char c) { return (c == '_') || (std::isalnum(static_cast<unsigned char>(c)) != 0); }

        std::size_t skipSpaces(const std::string &line,
                               std::size_t index) {
            while ((index < line.size()) && isSpace(line[index])) {
                index++;
            }
            return index;
        }

        std::size_t runLength(const std::string &line,
                              const std::size_t index,
                              const char marker) {
            auto end = index;
            while ((end < line.size()) && (line[end] == marker)) {
                end++;
            }
            return end - index;
        }

        bool isThematicBreak(const std::string &line,
                             const std::size_t index) {
            const auto marker = line[index];
            if ((marker != '-') && (marker != '*') && (marker != '_')) {
                return false;
            }
            auto count = std::size_t{0};
            for (auto position = index; position < line.size(); position++) {
                if (line[position] == marker) {
                    count++;
                } else if (!isSpace(line[position])) {
                    return false;
                }
            }
            return count >= 3;
        }

        bool isSetextUnderline(const std::string &line,
                               const std::size_t index) {
            if (line[index] != '=') {
                return false;
            }
            const auto end = index + runLength(line, index, '=');
            return skipSpaces(line, end) >= line.size();
        }

        bool isTaskMarker(const std::string &line,
                          const std::size_t index) {
            if ((index + 2) >= line.size()) {
                return false;
            }
            if ((line[index] != '[') || (line[index + 2] != ']')) {
                return false;
            }
            const auto state = line[index + 1];
            return (state == ' ') || (state == 'x') || (state == 'X');
        }

        TokenType emphasisType(const char marker,
                               const std::size_t length) {
            if (marker == '~') {
                return TokenType::COMMENT;
            }
            return length == 1 ? TokenType::TYPE : TokenType::CONSTANT;
        }

    }

    std::uint32_t MarkdownSyntaxHighlighter::continueFence(const std::string &line,
                                                           const std::uint32_t state,
                                                           std::vector<Token> &tokens) {
        const auto data = stateData(state);
        const auto marker = (data & 1) == 0 ? '`' : '~';
        const auto length = data >> 1;
        const auto start = skipSpaces(line, 0);
        const auto run = runLength(line, start, marker);
        if ((run >= length) && (skipSpaces(line, start + run) >= line.size())) {
            tokens.push_back({start, run, TokenType::OPERATOR});
            return STATE_NONE;
        }
        if (!line.empty()) {
            tokens.push_back({0, line.size(), TokenType::STRING});
        }
        return state;
    }

    std::size_t MarkdownSyntaxHighlighter::scanCode(const std::string &line,
                                                    const std::size_t index,
                                                    std::vector<Token> &tokens) {
        const auto size = line.size();
        const auto length = runLength(line, index, '`');
        auto position = index + length;
        while (position < size) {
            if (line[position] != '`') {
                position++;
                continue;
            }
            const auto closing = runLength(line, position, '`');
            if (closing == length) {
                tokens.push_back({index, position + closing - index, TokenType::STRING});
                return position + closing;
            }
            position += closing;
        }
        return index + length;
    }

    std::size_t MarkdownSyntaxHighlighter::scanAngle(const std::string &line,
                                                     const std::size_t index,
                                                     std::vector<Token> &tokens) {
        const auto end = line.find('>', index + 1);
        if (end == std::string::npos) {
            return index + 1;
        }
        const auto content = std::string_view{line}.substr(index + 1, end - index - 1);
        if (content.empty() || (content.find('<') != std::string_view::npos)) {
            return index + 1;
        }
        if ((content.find(' ') == std::string_view::npos) &&
            ((content.find("://") != std::string_view::npos) || (content.find('@') != std::string_view::npos))) {
            tokens.push_back({index, end + 1 - index, TokenType::STRING});
            return end + 1;
        }
        if ((content[0] == '/') || (content[0] == '!') || (std::isalpha(static_cast<unsigned char>(content[0])) != 0)) {
            tokens.push_back({index, end + 1 - index, TokenType::PREPROCESSOR});
            return end + 1;
        }
        return index + 1;
    }

    std::size_t MarkdownSyntaxHighlighter::scanLink(const std::string &line,
                                                    const std::size_t index,
                                                    std::vector<Token> &tokens) {
        const auto size = line.size();
        auto position = index + 1;
        auto depth = 1;
        while ((position < size) && (depth > 0)) {
            if (line[position] == '\\') {
                position = std::min(position + 2, size);
                continue;
            }
            if (line[position] == '[') {
                depth++;
            } else if (line[position] == ']') {
                depth--;
            }
            position++;
        }
        if (depth != 0) {
            return index + 1;
        }

        const auto closing = position - 1;
        tokens.push_back({index, 1, TokenType::OPERATOR});
        if (closing > (index + 1)) {
            tokens.push_back({index + 1, closing - index - 1, TokenType::FUNCTION});
        }
        tokens.push_back({closing, 1, TokenType::OPERATOR});
        if (position >= size) {
            return position;
        }

        if (line[position] == ':') {
            tokens.push_back({position, 1, TokenType::OPERATOR});
            const auto destination = skipSpaces(line, position + 1);
            if (destination < size) {
                tokens.push_back({destination, size - destination, TokenType::STRING});
            }
            return size;
        }

        if ((line[position] != '(') && (line[position] != '[')) {
            return position;
        }
        const auto opening = line[position];
        const auto terminator = opening == '(' ? ')' : ']';
        auto target = position + 1;
        auto level = 1;
        while ((target < size) && (level > 0)) {
            if (line[target] == '\\') {
                target = std::min(target + 2, size);
                continue;
            }
            if (line[target] == opening) {
                level++;
            } else if (line[target] == terminator) {
                level--;
            }
            target++;
        }
        if (level != 0) {
            return position;
        }
        tokens.push_back({position, 1, TokenType::OPERATOR});
        if ((target - 1) > (position + 1)) {
            tokens.push_back(
                {position + 1, target - position - 2, opening == '(' ? TokenType::STRING : TokenType::FUNCTION});
        }
        tokens.push_back({target - 1, 1, TokenType::OPERATOR});
        return target;
    }

    std::size_t MarkdownSyntaxHighlighter::scanEmphasis(const std::string &line,
                                                        const std::size_t index,
                                                        std::vector<Token> &tokens) {
        const auto size = line.size();
        const auto marker = line[index];
        const auto run = runLength(line, index, marker);
        const auto length = marker == '~' ? std::size_t{2} : std::min(run, MAX_EMPHASIS_LENGTH);
        if ((marker == '~') && (run != 2)) {
            return index + run;
        }
        const auto content = index + length;
        if ((content >= size) || isSpace(line[content])) {
            return index + run;
        }
        if ((marker == '_') && (index > 0) && isWordChar(line[index - 1])) {
            return index + run;
        }

        auto position = content;
        while (position < size) {
            if (line[position] == '\\') {
                position = std::min(position + 2, size);
                continue;
            }
            if (line[position] != marker) {
                position++;
                continue;
            }
            const auto closing = runLength(line, position, marker);
            if ((closing >= length) && !isSpace(line[position - 1])) {
                tokens.push_back({index, position + length - index, emphasisType(marker, length)});
                return position + length;
            }
            position += closing;
        }
        return index + run;
    }

    std::size_t MarkdownSyntaxHighlighter::scanBlockPrefix(const std::string &line,
                                                           const std::size_t index,
                                                           std::vector<Token> &tokens,
                                                           std::uint32_t &state) {
        const auto size = line.size();
        auto start = skipSpaces(line, index);
        if (start >= size) {
            return size;
        }

        while (line[start] == '>') {
            tokens.push_back({start, 1, TokenType::OPERATOR});
            start = skipSpaces(line, start + 1);
            if (start >= size) {
                return size;
            }
        }

        if ((line[start] == '`') || (line[start] == '~')) {
            const auto marker = line[start];
            if (const auto run = runLength(line, start, marker); run >= MIN_FENCE_LENGTH) {
                tokens.push_back({start, run, TokenType::OPERATOR});
                if (const auto info = skipSpaces(line, start + run); info < size) {
                    tokens.push_back({info, size - info, TokenType::TYPE});
                }
                state = makeState(FENCED_CODE, (run << 1) | (marker == '~' ? 1 : 0));
                return size;
            }
        }

        if (isThematicBreak(line, start) || isSetextUnderline(line, start)) {
            tokens.push_back({start, size - start, line[start] == '=' ? TokenType::KEYWORD : TokenType::OPERATOR});
            return size;
        }

        if (line[start] == '#') {
            const auto run = runLength(line, start, '#');
            if ((run <= MAX_HEADING_LEVEL) && (((start + run) >= size) || isSpace(line[start + run]))) {
                tokens.push_back({start, size - start, TokenType::KEYWORD});
                return size;
            }
        }

        auto marked = false;
        if ((line[start] == '-') || (line[start] == '+') || (line[start] == '*')) {
            if (((start + 1) >= size) || isSpace(line[start + 1])) {
                tokens.push_back({start, 1, TokenType::OPERATOR});
                start = skipSpaces(line, start + 1);
                marked = true;
            }
        } else if (isDigit(line[start])) {
            auto end = start;
            while ((end < size) && isDigit(line[end])) {
                end++;
            }
            if ((end < size) && ((line[end] == '.') || (line[end] == ')')) &&
                (((end + 1) >= size) || isSpace(line[end + 1]))) {
                tokens.push_back({start, end + 1 - start, TokenType::NUMBER});
                start = skipSpaces(line, end + 1);
                marked = true;
            }
        }
        if (marked && (start < size) && isTaskMarker(line, start)) {
            tokens.push_back({start, 3, TokenType::CONSTANT});
            start += 3;
        }
        return start;
    }

    std::uint32_t MarkdownSyntaxHighlighter::scanInline(const std::string &line,
                                                        std::size_t index,
                                                        std::vector<Token> &tokens) {
        const auto size = line.size();
        while (index < size) {
            const auto c = line[index];
            if (c == '\\') {
                index = std::min(index + 2, size);
                continue;
            }
            if (c == '`') {
                index = scanCode(line, index, tokens);
                continue;
            }
            if (c == '<') {
                if (line.compare(index, HTML_COMMENT_OPEN.size(), HTML_COMMENT_OPEN) == 0) {
                    const auto end = line.find(HTML_COMMENT_CLOSE, index + HTML_COMMENT_OPEN.size());
                    if (end == std::string::npos) {
                        tokens.push_back({index, size - index, TokenType::COMMENT});
                        return makeState(HTML_COMMENT);
                    }
                    const auto stop = end + HTML_COMMENT_CLOSE.size();
                    tokens.push_back({index, stop - index, TokenType::COMMENT});
                    index = stop;
                    continue;
                }
                index = scanAngle(line, index, tokens);
                continue;
            }
            if ((c == '!') && ((index + 1) < size) && (line[index + 1] == '[')) {
                tokens.push_back({index, 1, TokenType::OPERATOR});
                index++;
                continue;
            }
            if (c == '[') {
                index = scanLink(line, index, tokens);
                continue;
            }
            if ((c == '*') || (c == '_') || (c == '~')) {
                index = scanEmphasis(line, index, tokens);
                continue;
            }
            if (c == '|') {
                tokens.push_back({index, 1, TokenType::OPERATOR});
                index++;
                continue;
            }
            index++;
        }
        return STATE_NONE;
    }

    std::uint32_t MarkdownSyntaxHighlighter::tokenize(const std::string &line,
                                                      const std::uint32_t state,
                                                      std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};

        if (stateKind(state) == FENCED_CODE) {
            return continueFence(line, state, tokens);
        }

        if (stateKind(state) == HTML_COMMENT) {
            const auto end = line.find(HTML_COMMENT_CLOSE);
            if (end == std::string::npos) {
                if (size > 0) {
                    tokens.push_back({0, size, TokenType::COMMENT});
                }
                return state;
            }
            index = end + HTML_COMMENT_CLOSE.size();
            tokens.push_back({0, index, TokenType::COMMENT});
        } else {
            auto opened = STATE_NONE;
            index = scanBlockPrefix(line, 0, tokens, opened);
            if (opened != STATE_NONE) {
                return opened;
            }
        }
        return scanInline(line, index, tokens);
    }

}
