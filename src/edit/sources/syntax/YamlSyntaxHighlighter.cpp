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

module etabli.edit.sources.syntax_yaml;

import std;
import etabli.edit.sources.syntax;

namespace etabli::edit {

    namespace {

        constexpr std::string_view WHITESPACE{" \t\r"};
        constexpr std::string_view FLOW_PUNCTUATION{"[]{},"};
        constexpr std::uint32_t BLOCK_SCALAR{1u << 31};
        constexpr std::uint32_t BLOCK_IMPLICIT_INDENT{1u << 30};
        constexpr std::uint32_t SINGLE_QUOTE{1};
        constexpr std::uint32_t DOUBLE_QUOTE{2};
        constexpr std::uint32_t QUOTE_MASK{3};

        bool isSeparation(
            const std::string_view text,
            const std::size_t index) {
            return index == text.size() || WHITESPACE.find(text[index]) != std::string_view::npos;
        }

        bool isMappingSeparator(
            const std::string_view text,
            const std::size_t index,
            const bool flow) {
            return text[index] == ':' && (isSeparation(text, index + 1) ||
                                          (flow && FLOW_PUNCTUATION.find(text[index + 1]) != std::string_view::npos));
        }

        std::uint32_t blockIndentIndicator(const std::string_view header) {
            const auto digits = header.find_first_of("123456789");
            return digits == std::string_view::npos ? 0u : static_cast<std::uint32_t>(header[digits] - '0');
        }

        bool isBlockHeader(const std::string_view word) {
            if (word.size() > 3 || (word.front() != '|' && word.front() != '>')) {
                return false;
            }
            const auto suffix = word.substr(1);
            constexpr std::string_view digits{"123456789"};
            constexpr std::string_view signs{"+-"};
            if (suffix.size() < 2) {
                return suffix.empty() || digits.find(suffix.front()) != std::string_view::npos ||
                       signs.find(suffix.front()) != std::string_view::npos;
            }
            return (digits.find(suffix[0]) != std::string_view::npos &&
                    signs.find(suffix[1]) != std::string_view::npos) ||
                   (signs.find(suffix[0]) != std::string_view::npos &&
                    digits.find(suffix[1]) != std::string_view::npos);
        }

        TokenType plainScalarType(const std::string_view word) {
            constexpr std::array
                literals{"true", "True", "TRUE", "false", "False", "FALSE", "null", "Null", "NULL", "~"};
            if (std::ranges::find(literals, word) != literals.end()) {
                return TokenType::CONSTANT;
            }
            auto number = word;
            if (number.starts_with('+') || number.starts_with('-')) {
                number.remove_prefix(1);
            }
            constexpr std::array<std::string_view, 6> special{".inf", ".Inf", ".INF", ".nan", ".NaN", ".NAN"};
            if (std::ranges::find(special, number) != special.end()) {
                return TokenType::NUMBER;
            }
            if (number.starts_with("0x") || number.starts_with("0o")) {
                const auto base = number[1] == 'x' ? 16 : 8;
                number.remove_prefix(2);
                std::uint64_t value{};
                const auto end = number.data() + number.size();
                const auto result = std::from_chars(number.data(), end, value, base);
                return (result.ec == std::errc{} && result.ptr == end) ? TokenType::NUMBER : TokenType::STRING;
            }
            if (number.empty() || (number.front() != '.' && (number.front() < '0' || number.front() > '9'))) {
                return TokenType::STRING;
            }
            double value{};
            const auto end = number.data() + number.size();
            const auto result = std::from_chars(number.data(), end, value);
            return result.ptr == end ? TokenType::NUMBER : TokenType::STRING;
        }

    }

    std::uint32_t YamlSyntaxHighlighter::tokenize(
        const std::string &line,
        std::uint32_t state,
        std::vector<Token> &tokens) const {
        const std::string_view text{line};
        const auto first = text.find_first_not_of(WHITESPACE);
        if ((state & BLOCK_SCALAR) != 0) {
            const auto minimumIndent = state & ~(BLOCK_SCALAR | BLOCK_IMPLICIT_INDENT);
            if (first == std::string_view::npos || first >= minimumIndent) {
                if (first != std::string_view::npos && (state & BLOCK_IMPLICIT_INDENT) != 0) {
                    state = BLOCK_SCALAR | static_cast<std::uint32_t>(first);
                }
                if (!text.empty()) {
                    tokens.push_back({0, text.size(), TokenType::STRING});
                }
                return state;
            }
            state = STATE_NONE;
        }

        auto flowDepth = state >> 2;
        auto quote = state & QUOTE_MASK;
        auto index = quote == 0 ? std::min(first, text.size()) : std::size_t{0};
        auto parentIndent = first;
        auto adjacentQuotedKey = false;
        while (index < text.size()) {
            const auto start = index;
            const auto c = text[index];
            if (quote != 0 || c == '\'' || c == '"') {
                if (quote == 0) {
                    quote = c == '\'' ? SINGLE_QUOTE : DOUBLE_QUOTE;
                    ++index;
                }
                const auto delimiter = quote == SINGLE_QUOTE ? '\'' : '"';
                while (index < text.size()) {
                    const auto current = text[index++];
                    if ((quote == DOUBLE_QUOTE && current == '\\') ||
                        (quote == SINGLE_QUOTE && current == delimiter && index < text.size() &&
                         text[index] == delimiter)) {
                        index = std::min(index + 1, text.size());
                    } else if (current == delimiter) {
                        quote = 0;
                        break;
                    }
                }
                const auto next = text.find_first_not_of(WHITESPACE, index);
                const auto key = quote == 0 && next != std::string_view::npos && text[next] == ':' &&
                                 (flowDepth != 0 || isMappingSeparator(text, next, false));
                tokens.push_back({start, index - start, key ? TokenType::TYPE : TokenType::STRING});
                if (key) {
                    parentIndent = start;
                }
                adjacentQuotedKey = key;
                continue;
            }

            if (isSeparation(text, index)) {
                ++index;
                continue;
            }
            if (c == '#') {
                tokens.push_back({index, text.size() - index, TokenType::COMMENT});
                break;
            }
            if (index == 0 && c == '%') {
                const auto end = text.find_first_of(WHITESPACE);
                const auto length = std::min(end, text.size());
                tokens.push_back({index, length, TokenType::PREPROCESSOR});
                index = length;
                continue;
            }
            if (index == 0 && (text.starts_with("---") || text.starts_with("...")) && isSeparation(text, 3)) {
                tokens.push_back({index, 3, TokenType::PREPROCESSOR});
                index += 3;
                continue;
            }

            if (c == '[' || c == '{') {
                ++flowDepth;
            } else if (flowDepth != 0 && (c == ']' || c == '}')) {
                --flowDepth;
            } else if (!((c == ':' && adjacentQuotedKey) || isMappingSeparator(text, index, flowDepth != 0) ||
                         (flowDepth != 0 && c == ',') || ((c == '-' || c == '?') && isSeparation(text, index + 1)))) {
                const auto property = c == '&' || c == '*' || c == '!';
                if (text.substr(index).starts_with("!<") && text.find('>', index + 2) != std::string_view::npos) {
                    index = text.find('>', index + 2) + 1;
                } else {
                    ++index;
                    while (index < text.size() && !isMappingSeparator(text, index, flowDepth != 0) &&
                           (flowDepth == 0 || FLOW_PUNCTUATION.find(text[index]) == std::string_view::npos) &&
                           !(isSeparation(text, index) &&
                             (property || (index + 1 < text.size() && text[index + 1] == '#')))) {
                        ++index;
                    }
                }
                const auto end = text.find_last_not_of(WHITESPACE, index - 1) + 1;
                const auto word = text.substr(start, end - start);
                if (flowDepth == 0 && isBlockHeader(word)) {
                    tokens.push_back({start, word.size(), TokenType::OPERATOR});
                    if (index < text.size() && isSeparation(text, index)) {
                        const auto comment = text.find_first_not_of(WHITESPACE, index);
                        if (comment != std::string_view::npos && text[comment] == '#') {
                            tokens.push_back({comment, text.size() - comment, TokenType::COMMENT});
                        }
                    }
                    const auto indent = blockIndentIndicator(word);
                    if (indent == 0) {
                        return BLOCK_SCALAR | BLOCK_IMPLICIT_INDENT | static_cast<std::uint32_t>(parentIndent + 1);
                    }
                    return BLOCK_SCALAR | static_cast<std::uint32_t>(parentIndent + indent);
                }
                const auto key = !property && index < text.size() && isMappingSeparator(text, index, flowDepth != 0);
                const auto type = property ? TokenType::BUILTIN : (key ? TokenType::TYPE : plainScalarType(word));
                tokens.push_back({start, word.size(), type});
                if (key) {
                    parentIndent = start;
                }
                adjacentQuotedKey = false;
                continue;
            }

            tokens.push_back({index, 1, TokenType::OPERATOR});
            adjacentQuotedKey = false;
            ++index;
        }
        return (flowDepth << 2) | quote;
    }

}
