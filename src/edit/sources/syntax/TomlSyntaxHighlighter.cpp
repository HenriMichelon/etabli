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

module etabli.edit.sources.syntax_toml;

import std;
import etabli.edit.sources.syntax;

namespace etabli::edit {

    std::uint32_t TomlSyntaxHighlighter::tokenize(
        const std::string &line,
        const std::uint32_t state,
        std::vector<Token> &tokens) const {
        constexpr std::string_view whitespace{" \t\r"};
        constexpr std::string_view punctuation{"[]{},="};
        constexpr std::uint32_t quoteMask{3};
        constexpr std::uint32_t basicString{1};
        constexpr std::uint32_t literalString{2};
        constexpr auto keyPart = R"toml((?:[A-Za-z0-9_-]+|"(?:[^"\\]|\\.)*"|'[^']*'))toml";
        static const auto keyPath = std::string{keyPart} + "(?:[ \t]*\\.[ \t]*" + keyPart + ")*";
        static const std::regex assignment{"(" + keyPath + ")[ \t]*="};
        static const std::regex table{R"(\[\[?[ \t]*)" + keyPath + R"([ \t]*\]\]?)"};
        static const std::regex datetime{
            R"((?:(?:[0-9]{4}-[0-9]{2}-[0-9]{2})(?:[Tt ][0-9]{2}:[0-9]{2}:[0-9]{2}(?:\.[0-9]+)?(?:[Zz]|[+-][0-9]{2}:[0-9]{2})?)?|[0-9]{2}:[0-9]{2}:[0-9]{2}(?:\.[0-9]+)?))"};
        static const std::regex number{
            R"((?:0x[0-9A-Fa-f](?:_?[0-9A-Fa-f])*|0o[0-7](?:_?[0-7])*|0b[01](?:_?[01])*|[+-]?(?:inf|nan|[0-9](?:_?[0-9])*(?:\.[0-9](?:_?[0-9])*)?(?:[eE][+-]?[0-9](?:_?[0-9])*)?)))"};

        const auto text = std::string_view{line};
        auto quoteState = state & quoteMask;
        auto arrayDepth = state >> 2;
        auto index = std::size_t{0};
        const auto first = text.find_first_not_of(whitespace);
        while (index < text.size()) {
            const auto start = index;
            const auto c = text[index];
            std::cmatch match;
            const auto matchAt = [&](const std::regex &pattern) {
                return std::regex_search(
                    text.data() + index,
                    text.data() + text.size(),
                    match,
                    pattern,
                    std::regex_constants::match_continuous);
            };
            if (quoteState == STATE_NONE &&
                (c == '"' || c == '\'' || c == '-' || c == '_' || std::isalnum(static_cast<unsigned char>(c)) != 0) &&
                matchAt(assignment)) {
                const auto length = static_cast<std::size_t>(match.length(1));
                tokens.push_back({start, length, TokenType::KEYWORD});
                index += length;
                continue;
            }
            if (quoteState != STATE_NONE || c == '"' || c == '\'') {
                const auto quote = quoteState == STATE_NONE ? c : (quoteState == basicString ? '"' : '\'');
                const auto delimiter = quote == '"' ? std::string_view{"\"\"\""} : std::string_view{"'''"};
                const auto multiline = quoteState != STATE_NONE || text.substr(index).starts_with(delimiter);
                if (quoteState == STATE_NONE) {
                    index += multiline ? delimiter.size() : 1;
                }

                auto closed = false;
                while (index < text.size()) {
                    if (quote == '"' && text[index] == '\\') {
                        index += std::min(std::size_t{2}, text.size() - index);
                        continue;
                    }
                    if (multiline && text.substr(index).starts_with(delimiter)) {
                        index += delimiter.size();
                        for (auto extra = 0; extra < 2 && index < text.size() && text[index] == quote; ++extra) {
                            ++index;
                        }
                        closed = true;
                        break;
                    }
                    if (!multiline && text[index] == quote) {
                        ++index;
                        closed = true;
                        break;
                    }
                    ++index;
                }
                quoteState = multiline && !closed ? (quote == '"' ? basicString : literalString) : STATE_NONE;
                tokens.push_back({start, index - start, closed || multiline ? TokenType::STRING : TokenType::ERROR});
                continue;
            }

            if (whitespace.contains(c)) {
                ++index;
                continue;
            }
            if (c == '#') {
                tokens.push_back({start, text.size() - start, TokenType::COMMENT});
                break;
            }

            if (index == first && arrayDepth == 0 && c == '[' && matchAt(table)) {
                const auto length = static_cast<std::size_t>(match.length());
                tokens.push_back({start, length, TokenType::TYPE});
                index += length;
                continue;
            }

            if (punctuation.contains(c)) {
                if (c == '[' && arrayDepth < (std::numeric_limits<std::uint32_t>::max() >> 2)) {
                    ++arrayDepth;
                } else if (c == ']' && arrayDepth > 0) {
                    --arrayDepth;
                }
                tokens.push_back({start, 1, TokenType::OPERATOR});
                ++index;
                continue;
            }

            if (matchAt(datetime)) {
                const auto end = index + static_cast<std::size_t>(match.length());
                if (end == text.size() || whitespace.contains(text[end]) || punctuation.contains(text[end]) ||
                    text[end] == '#') {
                    tokens.push_back({start, end - start, TokenType::CONSTANT});
                    index = end;
                    continue;
                }
            }

            index = text.find_first_of(" \t\r[]{},=#", index + 1);
            if (index == std::string_view::npos) {
                index = text.size();
            }
            const auto word = text.substr(start, index - start);
            if (word == "true" || word == "false") {
                tokens.push_back({start, word.size(), TokenType::CONSTANT});
            } else if (std::regex_match(word.begin(), word.end(), number)) {
                tokens.push_back({start, word.size(), TokenType::NUMBER});
            }
        }
        return (arrayDepth << 2) | quoteState;
    }

}
