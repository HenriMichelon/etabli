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

module etabli.edit.sources.syntax_log;

namespace etabli::edit {

    namespace {

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

    }

    bool LogSyntaxHighlighter::startsWithTimestamp(const std::string &line) {
        return (line.size() >= 9) && isDigit(line[0]) && isDigit(line[1]) && (line[2] == ':') && isDigit(line[3]) &&
               isDigit(line[4]) && (line[5] == ':') && isDigit(line[6]) && isDigit(line[7]) && (line[8] == ' ');
    }

    std::uint32_t LogSyntaxHighlighter::tokenize(const std::string &line,
                                                 std::uint32_t,
                                                 std::vector<Token> &tokens) const {
        const auto size = line.size();
        if (size == 0) {
            return STATE_NONE;
        }

        if (!startsWithTimestamp(line)) {
            return STATE_NONE;
        }
        tokens.push_back({0, 8, TokenType::NUMBER});

        constexpr auto tagStart = std::size_t{9};
        constexpr auto tagLength = std::size_t{5};
        if ((tagStart + tagLength) > size) {
            return STATE_NONE;
        }
        const auto tag = line.substr(tagStart, tagLength);

        auto tagType = TokenType::TEXT;
        auto bodyType = TokenType::TEXT;
        if ((tag == "TRACE") || (tag == "DEBUG")) {
            tagType = TokenType::COMMENT;
        } else if (tag == "INFO ") {
            tagType = TokenType::TYPE;
        } else if (tag == "GAME1") {
            tagType = TokenType::STRING;
        } else if (tag == "GAME2") {
            tagType = TokenType::BUILTIN;
        } else if (tag == "GAME3") {
            tagType = TokenType::PREPROCESSOR;
        } else if (tag == "WARN ") {
            tagType = TokenType::CONSTANT;
            bodyType = TokenType::CONSTANT;
        } else if ((tag == "ERROR") || (tag == "CRIT ")) {
            tagType = TokenType::ERROR;
            bodyType = TokenType::ERROR;
        } else if (tag == "=====") {
            tagType = TokenType::FUNCTION;
        } else {

            return STATE_NONE;
        }
        tokens.push_back({tagStart, tagLength, tagType});

        if (bodyType != TokenType::TEXT) {
            const auto messageStart = tagStart + tagLength;
            if (messageStart < size) {
                tokens.push_back({messageStart, size - messageStart, bodyType});
            }
        }
        return STATE_NONE;
    }

}
