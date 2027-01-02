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

module etabli.edit.sources.syntax_markup;

namespace etabli::edit {

    namespace {

        bool isSpace(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

        bool isNameStart(const char c) {
            return (c == '_') || (c == ':') || (std::isalpha(static_cast<unsigned char>(c)) != 0);
        }

        bool isNameChar(const char c) {
            return (c == '_') || (c == ':') || (c == '-') || (c == '.') ||
                   (std::isalnum(static_cast<unsigned char>(c)) != 0);
        }

        bool isEntityChar(const char c) { return (c == '#') || (std::isalnum(static_cast<unsigned char>(c)) != 0); }

        bool isUnquotedValueChar(const char c) {
            return !isSpace(c) && (c != '>') && (c != '"') && (c != '\'') && (c != '=') && (c != '`');
        }

    }

    std::size_t MarkupSyntaxHighlighter::scanComment(const std::string &line,
                                                     const std::size_t index,
                                                     std::vector<Token> &tokens,
                                                     Mode &mode) {
        const auto size = line.size();
        const auto close = line.find("-->", index);
        if (close == std::string::npos) {
            if (index < size) {
                tokens.push_back({index, size - index, TokenType::COMMENT});
            }
            mode = COMMENT;
            return size;
        }
        tokens.push_back({index, close + 3 - index, TokenType::COMMENT});
        mode = CONTENT;
        return close + 3;
    }

    std::size_t MarkupSyntaxHighlighter::scanCData(const std::string &line,
                                                   const std::size_t index,
                                                   std::vector<Token> &tokens,
                                                   Mode &mode) {
        const auto size = line.size();
        const auto close = line.find("]]>", index);
        if (close == std::string::npos) {
            if (index < size) {
                tokens.push_back({index, size - index, TokenType::STRING});
            }
            mode = CDATA;
            return size;
        }
        tokens.push_back({index, close + 3 - index, TokenType::STRING});
        mode = CONTENT;
        return close + 3;
    }

    std::size_t MarkupSyntaxHighlighter::scanTagBody(const std::string &line,
                                                     std::size_t index,
                                                     std::vector<Token> &tokens,
                                                     Mode &mode) {
        const auto size = line.size();
        auto afterEquals = false;
        while (index < size) {
            const auto c = line[index];
            if (isSpace(c)) {
                index++;
                continue;
            }
            if (c == '>') {
                tokens.push_back({index, 1, TokenType::OPERATOR});
                mode = CONTENT;
                return index + 1;
            }
            if ((c == '/') && ((index + 1) < size) && (line[index + 1] == '>')) {
                tokens.push_back({index, 2, TokenType::OPERATOR});
                mode = CONTENT;
                return index + 2;
            }
            if ((c == '"') || (c == '\'')) {
                const auto quote = c;
                auto end = index + 1;
                auto unterminated = true;
                while (end < size) {
                    if (line[end] == quote) {
                        end++;
                        unterminated = false;
                        break;
                    }
                    end++;
                }
                tokens.push_back({index, end - index, unterminated ? TokenType::ERROR : TokenType::STRING});
                index = end;
                afterEquals = false;
                continue;
            }
            if (c == '=') {
                tokens.push_back({index, 1, TokenType::OPERATOR});
                index++;
                afterEquals = true;
                continue;
            }
            if (afterEquals && isUnquotedValueChar(c)) {
                auto end = index;
                while ((end < size) && isUnquotedValueChar(line[end])) {
                    end++;
                }
                tokens.push_back({index, end - index, TokenType::STRING});
                index = end;
                afterEquals = false;
                continue;
            }
            if (isNameStart(c)) {
                auto end = index;
                while ((end < size) && isNameChar(line[end])) {
                    end++;
                }
                tokens.push_back({index, end - index, TokenType::BUILTIN});
                index = end;
                afterEquals = false;
                continue;
            }
            tokens.push_back({index, 1, TokenType::ERROR});
            index++;
            afterEquals = false;
        }
        mode = TAG;
        return size;
    }

    std::size_t MarkupSyntaxHighlighter::scanContent(const std::string &line,
                                                     std::size_t index,
                                                     std::vector<Token> &tokens,
                                                     Mode &mode) {
        const auto size = line.size();
        const auto c = line[index];

        if (c == '<') {
            if (line.compare(index, 4, "<!--") == 0) {
                mode = COMMENT;
                return index;
            }
            if (line.compare(index, 9, "<![CDATA[") == 0) {
                mode = CDATA;
                return index;
            }
            if (line.compare(index, 2, "<?") == 0) {
                const auto end = line.find("?>", index + 2);
                if (end == std::string::npos) {
                    tokens.push_back({index, size - index, TokenType::PREPROCESSOR});
                    return size;
                }
                tokens.push_back({index, end + 2 - index, TokenType::PREPROCESSOR});
                return end + 2;
            }
            if (line.compare(index, 2, "<!") == 0) {
                const auto end = line.find('>', index);
                if (end == std::string::npos) {
                    tokens.push_back({index, size - index, TokenType::PREPROCESSOR});
                    return size;
                }
                tokens.push_back({index, end + 1 - index, TokenType::PREPROCESSOR});
                return end + 1;
            }

            auto pos = index + 1;
            if ((pos < size) && (line[pos] == '/')) {
                pos++;
            }
            tokens.push_back({index, pos - index, TokenType::OPERATOR});

            const auto nameStart = pos;
            while ((pos < size) && isNameChar(line[pos])) {
                pos++;
            }
            if (pos > nameStart) {
                tokens.push_back({nameStart, pos - nameStart, TokenType::TYPE});
            }

            mode = TAG;
            return pos;
        }

        if (c == '&') {
            auto end = index + 1;
            while ((end < size) && isEntityChar(line[end])) {
                end++;
            }
            if ((end < size) && (line[end] == ';') && (end > (index + 1))) {
                end++;
                tokens.push_back({index, end - index, TokenType::CONSTANT});
                return end;
            }
            return index + 1;
        }

        return index + 1;
    }

    std::uint32_t MarkupSyntaxHighlighter::tokenize(const std::string &line,
                                                    const std::uint32_t state,
                                                    std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};
        auto mode = static_cast<Mode>(state);

        while (index < size) {
            switch (mode) {
            case COMMENT:
                index = scanComment(line, index, tokens, mode);
                break;
            case CDATA:
                index = scanCData(line, index, tokens, mode);
                break;
            case TAG:
                index = scanTagBody(line, index, tokens, mode);
                break;
            case CONTENT:
            default:
                index = scanContent(line, index, tokens, mode);
                break;
            }
        }
        return static_cast<std::uint32_t>(mode);
    }

}
