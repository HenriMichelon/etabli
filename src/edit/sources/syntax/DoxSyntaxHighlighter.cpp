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

module etabli.edit.sources.syntax_dox;

namespace etabli::edit {

    namespace {

        bool isSpace(const char c) { return (c == ' ') || (c == '\t'); }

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

        std::pair<std::size_t,
                  std::size_t>
        findCommand(const std::string &line,
                    const std::string_view name) {
            for (std::size_t i = 0; i < line.size(); i++) {
                if ((line[i] != '@') && (line[i] != '\\')) {
                    continue;
                }
                if ((i + 1 + name.size()) > line.size()) {
                    continue;
                }
                auto match = true;
                for (std::size_t k = 0; k < name.size(); k++) {
                    if (std::tolower(static_cast<unsigned char>(line[i + 1 + k])) != name[k]) {
                        match = false;
                        break;
                    }
                }
                if (!match) {
                    continue;
                }
                const auto after = i + 1 + name.size();
                if ((after < line.size()) && isWordChar(line[after])) {
                    continue;
                }
                return {i, 1 + name.size()};
            }
            return {std::string::npos, 0};
        }

    }

    std::uint32_t DoxSyntaxHighlighter::continueLiteralBlock(const std::string &line,
                                                             const Mode mode,
                                                             const bool inComment,
                                                             std::vector<Token> &tokens) {
        const auto &endTag = mode == CODE ? std::string_view{"endcode"} : std::string_view{"endverbatim"};
        const auto [index, length] = findCommand(line, endTag);
        if (index == std::string::npos) {
            if (!line.empty()) {
                tokens.push_back({0, line.size(), TokenType::STRING});
            }
            return makeState(mode, inComment);
        }
        if (index > 0) {
            tokens.push_back({0, index, TokenType::STRING});
        }
        tokens.push_back({index, length, TokenType::PREPROCESSOR});
        return makeState(NONE, inComment);
    }

    std::uint32_t DoxSyntaxHighlighter::continueFence(const std::string &line,
                                                      const std::uint32_t state,
                                                      std::vector<Token> &tokens) {
        const auto inComment = stateInComment(state);
        const auto required = stateData(state);
        const auto start = skipSpaces(line, 0);
        const auto run = runLength(line, start, '`');
        if ((run >= required) && (skipSpaces(line, start + run) >= line.size())) {
            tokens.push_back({start, run, TokenType::OPERATOR});
            return makeState(NONE, inComment);
        }
        if (!line.empty()) {
            tokens.push_back({0, line.size(), TokenType::STRING});
        }
        return state;
    }

    std::size_t DoxSyntaxHighlighter::scanLink(const std::string &line,
                                               const std::size_t index,
                                               const std::size_t end,
                                               std::vector<Token> &tokens) {
        auto position = index + 1;
        auto depth = 1;
        while ((position < end) && (depth > 0)) {
            if (line[position] == '\\') {
                position = std::min(position + 2, end);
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

        const auto closingBracket = position - 1;
        tokens.push_back({index, 1, TokenType::OPERATOR});
        if (closingBracket > (index + 1)) {
            tokens.push_back({index + 1, closingBracket - index - 1, TokenType::FUNCTION});
        }
        tokens.push_back({closingBracket, 1, TokenType::OPERATOR});

        if ((position >= end) || (line[position] != '(')) {
            return position;
        }

        tokens.push_back({position, 1, TokenType::OPERATOR});
        const auto urlStart = position + 1;
        auto target = urlStart;
        auto parenDepth = 1;
        while ((target < end) && (parenDepth > 0)) {
            if (line[target] == '\\') {
                target = std::min(target + 2, end);
                continue;
            }
            if (line[target] == '(') {
                parenDepth++;
            } else if (line[target] == ')') {
                parenDepth--;
            }
            target++;
        }
        if (parenDepth != 0) {
            return position + 1;
        }

        const auto closingParen = target - 1;
        if (closingParen > urlStart) {
            tokens.push_back({urlStart, closingParen - urlStart, TokenType::STRING});
        }
        tokens.push_back({closingParen, 1, TokenType::OPERATOR});
        return target;
    }

    void DoxSyntaxHighlighter::scanDocContent(const std::string &line,
                                              const std::size_t start,
                                              const std::size_t end,
                                              std::vector<Token> &tokens,
                                              Mode &mode,
                                              std::size_t &data) {
        auto index = skipSpaces(line, start);

        if ((index < end) && (line[index] == '#')) {
            const auto run = runLength(line, index, '#');
            if ((run <= 6) && (((index + run) >= end) || isSpace(line[index + run]))) {
                tokens.push_back({index, end - index, TokenType::KEYWORD});
                return;
            }
        }

        if (index < end) {
            if (const auto run = runLength(line, index, '`'); run >= MIN_FENCE_LENGTH) {
                tokens.push_back({index, run, TokenType::OPERATOR});
                if (const auto info = skipSpaces(line, index + run); info < end) {
                    tokens.push_back({info, end - info, TokenType::TYPE});
                }
                mode = FENCED;
                data = run;
                return;
            }
        }

        while (index < end) {
            const auto c = line[index];

            if ((c == '@') || (c == '\\')) {
                auto wordEnd = index + 1;
                while ((wordEnd < end) && isWordChar(line[wordEnd])) {
                    wordEnd++;
                }
                if (wordEnd == (index + 1)) {
                    index++;
                    continue;
                }
                auto name = line.substr(index + 1, wordEnd - index - 1);
                std::ranges::transform(name, name.begin(), [](const unsigned char ch) {
                    return static_cast<char>(std::tolower(ch));
                });
                tokens.push_back({index, wordEnd - index, TokenType::PREPROCESSOR});
                if ((name == "code") || (name == "verbatim")) {
                    mode = name == "code" ? CODE : VERBATIM;
                    data = 0;
                    if (const auto info = skipSpaces(line, wordEnd); info < end) {
                        tokens.push_back({info, end - info, TokenType::TYPE});
                    }
                    return;
                }
                index = wordEnd;
                continue;
            }

            if (c == '`') {
                const auto run = runLength(line, index, '`');
                auto position = index + run;
                auto closed = false;
                while (position < end) {
                    if (line[position] != '`') {
                        position++;
                        continue;
                    }
                    const auto closingRun = runLength(line, position, '`');
                    if (closingRun == run) {
                        tokens.push_back({index, position + closingRun - index, TokenType::STRING});
                        index = position + closingRun;
                        closed = true;
                        break;
                    }
                    position += closingRun;
                }
                if (!closed) {
                    index += run;
                }
                continue;
            }

            if (c == '[') {
                index = scanLink(line, index, end, tokens);
                continue;
            }

            if (c == '<') {
                const auto close = line.find('>', index + 1);
                if ((close != std::string::npos) && (close < end)) {
                    tokens.push_back({index, close + 1 - index, TokenType::PREPROCESSOR});
                    index = close + 1;
                } else {
                    index++;
                }
                continue;
            }

            if ((c == '*') || (c == '_')) {
                const auto run = runLength(line, index, c);
                const auto length = std::min(run, std::size_t{2});
                const auto contentStart = index + length;
                auto matched = false;
                if ((contentStart < end) && !isSpace(line[contentStart])) {
                    auto position = contentStart;
                    while (position < end) {
                        if (line[position] != c) {
                            position++;
                            continue;
                        }
                        const auto closingRun = runLength(line, position, c);
                        if ((closingRun >= length) && !isSpace(line[position - 1])) {
                            tokens.push_back({index,
                                              position + length - index,
                                              length == 1 ? TokenType::TYPE : TokenType::CONSTANT});
                            index = position + length;
                            matched = true;
                            break;
                        }
                        position += closingRun;
                    }
                }
                if (!matched) {
                    index += run;
                }
                continue;
            }

            index++;
        }
    }

    std::uint32_t DoxSyntaxHighlighter::tokenize(const std::string &line,
                                                 const std::uint32_t state,
                                                 std::vector<Token> &tokens) const {
        const auto size = line.size();
        const auto mode = stateMode(state);
        const auto inComment = stateInComment(state);

        if (mode == FENCED) {
            return continueFence(line, state, tokens);
        }
        if ((mode == CODE) || (mode == VERBATIM)) {
            return continueLiteralBlock(line, mode, inComment, tokens);
        }

        if (!inComment) {
            const auto start = skipSpaces(line, 0);
            if (((start + 1) < size) && (line[start] == '/') && (line[start + 1] == '*')) {
                tokens.push_back({start, 2, TokenType::COMMENT});
                auto after = start + 2;
                if ((after < size) && ((line[after] == '*') || (line[after] == '!'))) {
                    tokens.push_back({after, 1, TokenType::COMMENT});
                    after++;
                }
                if (const auto closePos = line.find("*/", after); closePos != std::string::npos) {
                    auto newMode = NONE;
                    auto newData = std::size_t{0};
                    scanDocContent(line, after, closePos, tokens, newMode, newData);
                    tokens.push_back({closePos, 2, TokenType::COMMENT});
                    auto tailMode = NONE;
                    auto tailData = std::size_t{0};
                    scanDocContent(line, closePos + 2, size, tokens, tailMode, tailData);
                    return makeState(tailMode, false, tailData);
                }
                auto newMode = NONE;
                auto newData = std::size_t{0};
                scanDocContent(line, after, size, tokens, newMode, newData);
                return makeState(newMode, true, newData);
            }
            auto newMode = NONE;
            auto newData = std::size_t{0};
            scanDocContent(line, 0, size, tokens, newMode, newData);
            return makeState(newMode, false, newData);
        }

        auto contentStart = skipSpaces(line, 0);
        if ((contentStart < size) && (line[contentStart] == '*') &&
            !(((contentStart + 1) < size) && (line[contentStart + 1] == '/'))) {
            tokens.push_back({contentStart, 1, TokenType::COMMENT});
            contentStart++;
            if ((contentStart < size) && (line[contentStart] == ' ')) {
                contentStart++;
            }
        }
        if (const auto closePos = line.find("*/", contentStart); closePos != std::string::npos) {
            auto newMode = NONE;
            auto newData = std::size_t{0};
            scanDocContent(line, contentStart, closePos, tokens, newMode, newData);
            tokens.push_back({closePos, 2, TokenType::COMMENT});
            auto tailMode = NONE;
            auto tailData = std::size_t{0};
            scanDocContent(line, closePos + 2, size, tokens, tailMode, tailData);
            return makeState(tailMode, false, tailData);
        }
        auto newMode = NONE;
        auto newData = std::size_t{0};
        scanDocContent(line, contentStart, size, tokens, newMode, newData);
        return makeState(newMode, true, newData);
    }

}
