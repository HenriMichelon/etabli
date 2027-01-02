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

module etabli.edit.sources.syntax_css;

namespace etabli::edit {

    namespace {

        bool isSpace(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

        bool isHexDigit(const char c) {
            return (std::isdigit(static_cast<unsigned char>(c)) != 0) || ((c >= 'a') && (c <= 'f')) ||
                   ((c >= 'A') && (c <= 'F'));
        }

        bool isIdentStart(const char c) {
            return (c == '_') || (c == '-') || (std::isalpha(static_cast<unsigned char>(c)) != 0);
        }

        bool isIdentChar(const char c) {
            return (c == '_') || (c == '-') || (std::isalnum(static_cast<unsigned char>(c)) != 0);
        }

        constexpr auto punctuation = std::string_view{",;>+~()[]="};

    }

    std::size_t CssSyntaxHighlighter::scanComment(const std::string &line,
                                                  const std::size_t index,
                                                  std::vector<Token> &tokens,
                                                  bool &inComment) {
        const auto size = line.size();
        const auto close = line.find("*/", index);
        if (close == std::string::npos) {
            if (index < size) {
                tokens.push_back({index, size - index, TokenType::COMMENT});
            }
            inComment = true;
            return size;
        }
        tokens.push_back({index, close + 2 - index, TokenType::COMMENT});
        inComment = false;
        return close + 2;
    }

    std::uint32_t CssSyntaxHighlighter::tokenize(const std::string &line,
                                                 const std::uint32_t state,
                                                 std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};
        auto depth = state >> 1;
        auto inComment = (state & 1) != 0;

        if (inComment) {
            index = scanComment(line, 0, tokens, inComment);
            if (inComment) {
                return (depth << 1) | 1;
            }
        }

        while (index < size) {
            const auto c = line[index];
            const auto inDeclaration = depth > 0;

            if (isSpace(c)) {
                index++;
                continue;
            }
            if ((c == '/') && ((index + 1) < size) && (line[index + 1] == '*')) {
                index = scanComment(line, index, tokens, inComment);
                if (inComment) {
                    return (depth << 1) | 1;
                }
                continue;
            }
            if (c == '{') {
                tokens.push_back({index, 1, TokenType::OPERATOR});
                depth++;
                index++;
                continue;
            }
            if (c == '}') {
                tokens.push_back({index, 1, TokenType::OPERATOR});
                if (depth > 0) {
                    depth--;
                }
                index++;
                continue;
            }
            if ((c == '"') || (c == '\'')) {
                const auto quote = c;
                const auto start = index;
                auto end = index + 1;
                auto unterminated = true;
                while (end < size) {
                    if (line[end] == '\\') {
                        end = std::min(end + 2, size);
                        continue;
                    }
                    if (line[end] == quote) {
                        end++;
                        unterminated = false;
                        break;
                    }
                    end++;
                }
                tokens.push_back({start, end - start, unterminated ? TokenType::ERROR : TokenType::STRING});
                index = end;
                continue;
            }

            if (isDigit(c) || ((c == '.') && ((index + 1) < size) && isDigit(line[index + 1])) ||
                ((c == '-') && ((index + 1) < size) &&
                 (isDigit(line[index + 1]) ||
                  ((line[index + 1] == '.') && ((index + 2) < size) && isDigit(line[index + 2]))))) {
                const auto start = index;
                if (c == '-') {
                    index++;
                }
                if ((index < size) && (line[index] == '.')) {
                    index++;
                }
                while ((index < size) && isDigit(line[index])) {
                    index++;
                }
                if ((index < size) && (line[index] == '.') && ((index + 1) < size) && isDigit(line[index + 1])) {
                    index++;
                    while ((index < size) && isDigit(line[index])) {
                        index++;
                    }
                }
                while ((index < size) &&
                       (std::isalpha(static_cast<unsigned char>(line[index])) || (line[index] == '%'))) {
                    index++;
                }
                tokens.push_back({start, index - start, TokenType::NUMBER});
                continue;
            }
            if (c == '#') {
                const auto start = index;
                auto end = index + 1;
                while ((end < size) && isHexDigit(line[end])) {
                    end++;
                }
                const auto hexLength = end - (index + 1);
                const auto validColor = (hexLength == 3) || (hexLength == 4) || (hexLength == 6) || (hexLength == 8);
                if (inDeclaration && validColor && ((end >= size) || !isIdentChar(line[end]))) {
                    tokens.push_back({start, end - start, TokenType::CONSTANT});
                    index = end;
                    continue;
                }

                auto idEnd = index + 1;
                while ((idEnd < size) && isIdentChar(line[idEnd])) {
                    idEnd++;
                }
                tokens.push_back({start, idEnd - start, TokenType::FUNCTION});
                index = idEnd;
                continue;
            }
            if ((c == '.') && ((index + 1) < size) && (isIdentStart(line[index + 1]))) {

                const auto start = index;
                index++;
                while ((index < size) && isIdentChar(line[index])) {
                    index++;
                }
                tokens.push_back({start, index - start, TokenType::BUILTIN});
                continue;
            }
            if (c == '@') {
                const auto start = index;
                index++;
                while ((index < size) && isIdentChar(line[index])) {
                    index++;
                }
                tokens.push_back({start, index - start, TokenType::PREPROCESSOR});
                continue;
            }
            if (c == ':') {
                if (!inDeclaration) {

                    const auto start = index;
                    index++;
                    if ((index < size) && (line[index] == ':')) {
                        index++;
                    }
                    while ((index < size) && isIdentChar(line[index])) {
                        index++;
                    }
                    tokens.push_back({start, index - start, TokenType::KEYWORD});
                    continue;
                }
                tokens.push_back({index, 1, TokenType::OPERATOR});
                index++;
                continue;
            }
            if (c == '!') {
                const auto start = index;
                index++;
                if (line.compare(index, 9, "important") == 0) {
                    index += 9;
                    tokens.push_back({start, index - start, TokenType::KEYWORD});
                } else {
                    tokens.push_back({start, 1, TokenType::OPERATOR});
                }
                continue;
            }
            if (isIdentStart(c)) {
                const auto start = index;
                while ((index < size) && isIdentChar(line[index])) {
                    index++;
                }
                if (inDeclaration) {
                    auto probe = index;
                    while ((probe < size) && isSpace(line[probe])) {
                        probe++;
                    }
                    if ((probe < size) && (line[probe] == ':')) {
                        tokens.push_back({start, index - start, TokenType::KEYWORD});
                    } else if ((probe < size) && (line[probe] == '(')) {
                        tokens.push_back({start, index - start, TokenType::FUNCTION});
                    }

                } else {
                    tokens.push_back({start, index - start, TokenType::TYPE});
                }
                continue;
            }
            if (punctuation.find(c) != std::string_view::npos) {
                tokens.push_back({index, 1, TokenType::OPERATOR});
                index++;
                continue;
            }
            index++;
        }
        return (depth << 1) | (inComment ? 1 : 0);
    }

}
