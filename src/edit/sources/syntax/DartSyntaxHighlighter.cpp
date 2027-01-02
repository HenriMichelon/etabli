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

module etabli.edit.sources.syntax_dart;

import std;
import etabli.edit.sources.syntax;

namespace etabli::edit {

    std::uint32_t DartSyntaxHighlighter::tokenize(
        const std::string &line,
        const std::uint32_t state,
        std::vector<Token> &tokens) const {
        constexpr std::uint32_t tripleString{1};
        constexpr std::uint32_t singleQuote{2};
        constexpr std::uint32_t rawString{4};
        constexpr std::uint32_t commentShift{3};
        static const std::set<std::string_view> keywords{
            "abstract", "as",     "assert",  "async",      "augment",   "await",    "base",      "break",    "case",
            "catch",    "class",  "const",   "continue",   "covariant", "default",  "deferred",  "do",       "else",
            "enum",     "export", "extends", "extension",  "external",  "factory",  "final",     "finally",  "for",
            "get",      "hide",   "if",      "implements", "import",    "in",       "interface", "is",       "late",
            "library",  "mixin",  "new",     "of",         "on",        "operator", "part",      "required", "rethrow",
            "return",   "sealed", "set",     "show",       "static",    "super",    "switch",    "sync",     "this",
            "throw",    "try",    "typedef", "var",        "when",      "while",    "with",      "yield"};
        static const std::set<std::string_view> types{
            "BigInt", "DateTime", "Duration", "Enum",    "Function", "Future", "FutureOr", "Iterable", "List",
            "Map",    "Never",    "Null",     "Object",  "Record",   "Set",    "Stream",   "String",   "Symbol",
            "Type",   "bool",     "double",   "dynamic", "int",      "num",    "void"};
        static const std::regex number{
            R"((?:0[xX][0-9A-Fa-f](?:_?[0-9A-Fa-f])*|(?:[0-9](?:_?[0-9])*(?:\.[0-9](?:_?[0-9])*)?|\.[0-9](?:_?[0-9])*)(?:[eE][+-]?[0-9](?:_?[0-9])*)?))"};

        static constexpr std::array<std::string_view, 32> operators{
            "...?",
            ">>>=",
            "?"
            "?=",
            "?..",
            "...",
            ">>>",
            "<<=",
            ">>=",
            "~/=",
            "=>",
            "?.",
            "..",
            "??",
            "++",
            "--",
            "==",
            "!=",
            "<=",
            ">=",
            "&&",
            "||",
            "<<",
            ">>",
            "~/",
            "+=",
            "-=",
            "*=",
            "/=",
            "%=",
            "&=",
            "|=",
            "^="};

        const auto text = std::string_view{line};
        const auto isIdentifierStart = [](const unsigned char c) {
            return c == '_' || c >= 128 || std::isalpha(c) != 0;
        };
        const auto isIdentifierPart = [&](const unsigned char c) {
            return isIdentifierStart(c) || std::isdigit(c) != 0;
        };
        const auto isQuote = [](const char c) { return c == '\'' || c == '"'; };

        const auto isHexDigit = [](const unsigned char c) { return std::isxdigit(c) != 0; };
        const auto scanEscape = [&](const std::size_t start) {
            auto end = start + 1;
            if (end == text.size()) {
                return Token{start, 1, TokenType::ERROR};
            }

            const auto code = text[end++];
            if (code != 'x' && code != 'u') {
                return Token{start, end - start, TokenType::CONSTANT};
            }

            const auto braced = code == 'u' && end < text.size() && text[end] == '{';
            if (braced) {
                ++end;
            }
            const auto firstDigit = end;
            const auto limit = braced ? std::size_t{6} : (code == 'x' ? std::size_t{2} : std::size_t{4});
            while (end < text.size() && end - firstDigit < limit && isHexDigit(text[end])) {
                ++end;
            }
            auto valid = end - firstDigit == limit;
            if (braced) {
                const auto hasClosingBrace = end < text.size() && text[end] == '}';
                valid = end > firstDigit && hasClosingBrace;
                if (hasClosingBrace) {
                    ++end;
                }
            }
            return Token{start, end - start, valid ? TokenType::CONSTANT : TokenType::ERROR};
        };

        auto commentDepth = state >> commentShift;
        auto stringState = state & ((1u << commentShift) - 1);
        auto index = std::size_t{0};
        while (index < text.size()) {
            const auto start = index;
            if (commentDepth > 0 || text.substr(index).starts_with("/*")) {
                if (commentDepth == 0) {
                    ++commentDepth;
                    index += 2;
                }
                while (index < text.size() && commentDepth > 0) {
                    if (text.substr(index).starts_with("/*")) {
                        if (commentDepth < (std::numeric_limits<std::uint32_t>::max() >> commentShift)) {
                            ++commentDepth;
                        }
                        index += 2;
                    } else if (text.substr(index).starts_with("*/")) {
                        --commentDepth;
                        index += 2;
                    } else {
                        ++index;
                    }
                }
                tokens.push_back({start, index - start, TokenType::COMMENT});
                continue;
            }

            const auto c = static_cast<unsigned char>(text[index]);
            const auto rawPrefix = c == 'r' && index + 1 < text.size() && isQuote(text[index + 1]);
            if (stringState != STATE_NONE || isQuote(static_cast<char>(c)) || rawPrefix) {
                const auto continuing = stringState != STATE_NONE;
                const auto raw = continuing ? (stringState & rawString) != 0 : rawPrefix;
                const auto quote = continuing ? ((stringState & singleQuote) != 0 ? '\'' : '"')
                                              : text[index + (rawPrefix ? 1 : 0)];
                const auto delimiter = quote == '\'' ? std::string_view{"'''"} : std::string_view{"\"\"\""};
                index += !continuing && rawPrefix ? 1 : 0;
                const auto multiline = continuing || text.substr(index).starts_with(delimiter);
                if (!continuing) {
                    index += multiline ? delimiter.size() : 1;
                }

                auto segment = start;
                auto closed = false;
                while (index < text.size()) {
                    if (!raw && text[index] == '\\') {
                        if (index > segment) {
                            tokens.push_back({segment, index - segment, TokenType::STRING});
                        }
                        const auto escape = scanEscape(index);
                        tokens.push_back(escape);
                        index += escape.length;
                        segment = index;
                        continue;
                    }
                    if (multiline ? text.substr(index).starts_with(delimiter) : text[index] == quote) {
                        index += multiline ? delimiter.size() : 1;
                        closed = true;
                        break;
                    }
                    if (!raw && text[index] == '$' && index + 1 < text.size()) {
                        auto end = index + 1;
                        if (text[end] == '{') {
                            auto depth = std::size_t{1};
                            for (++end; end < text.size() && depth > 0;) {
                                if (isQuote(text[end])) {
                                    auto unterminated = false;
                                    auto continued = false;
                                    end = scanString(line, end + 1, text[end], unterminated, continued);
                                } else {
                                    if (text[end] == '{') {
                                        ++depth;
                                    } else if (text[end] == '}') {
                                        --depth;
                                    }
                                    ++end;
                                }
                            }
                            if (depth != 0) {
                                end = index + 1;
                            }
                        } else if (isIdentifierStart(static_cast<unsigned char>(text[end]))) {
                            do {
                                ++end;
                            } while (end < text.size() && isIdentifierPart(static_cast<unsigned char>(text[end])));
                        }
                        if (end > index + 1) {
                            if (index > segment) {
                                tokens.push_back({segment, index - segment, TokenType::STRING});
                            }
                            if (text[index + 1] == '{') {
                                tokens.push_back({index, 2, TokenType::OPERATOR});
                                const auto expressionStart = index + 2;
                                const auto firstExpressionToken = tokens.size();
                                tokenize(line.substr(expressionStart, end - expressionStart - 1), STATE_NONE, tokens);
                                for (auto tokenIndex = firstExpressionToken; tokenIndex < tokens.size(); ++tokenIndex) {
                                    tokens[tokenIndex].start += expressionStart;
                                }
                                tokens.push_back({end - 1, 1, TokenType::OPERATOR});
                            } else {
                                tokens.push_back({index, 1, TokenType::OPERATOR});
                                tokens.push_back({index + 1, end - index - 1, TokenType::BUILTIN});
                            }
                            index = end;
                            segment = end;
                            continue;
                        }
                    }
                    ++index;
                }
                if (index > segment) {
                    tokens.push_back(
                        {segment, index - segment, closed || multiline ? TokenType::STRING : TokenType::ERROR});
                }
                stringState = multiline && !closed
                                  ? tripleString | (raw ? rawString : 0u) | (quote == '\'' ? singleQuote : 0u)
                                  : STATE_NONE;
                continue;
            }
            if (text.substr(index).starts_with("//") || (index == 0 && text.starts_with("#!"))) {
                tokens.push_back({start, text.size() - start, TokenType::COMMENT});
                break;
            }
            if (std::isdigit(c) != 0 || c == '.') {
                std::cmatch match;
                if (std::regex_search(
                        text.data() + index,
                        text.data() + text.size(),
                        match,
                        number,
                        std::regex_constants::match_continuous)) {
                    const auto length = static_cast<std::size_t>(match.length());
                    tokens.push_back({start, length, TokenType::NUMBER});
                    index += length;
                    continue;
                }
            }
            if (c == '@' && index + 1 < text.size() && isIdentifierStart(text[index + 1])) {
                index += 2;
                while (index < text.size()) {
                    if (isIdentifierPart(text[index]) || text[index] == '$') {
                        ++index;
                    } else if (text[index] == '.' && index + 1 < text.size() && isIdentifierStart(text[index + 1])) {
                        index += 2;
                    } else {
                        break;
                    }
                }
                tokens.push_back({start, index - start, TokenType::PREPROCESSOR});
                continue;
            }
            if (isIdentifierStart(c) || c == '$') {
                do {
                    ++index;
                } while (index < text.size() &&
                         (isIdentifierPart(static_cast<unsigned char>(text[index])) || text[index] == '$'));
                const auto word = text.substr(start, index - start);
                if (keywords.contains(word)) {
                    tokens.push_back({start, word.size(), TokenType::KEYWORD});
                } else if (types.contains(word)) {
                    tokens.push_back({start, word.size(), TokenType::TYPE});
                } else if (word == "true" || word == "false" || word == "null") {
                    tokens.push_back({start, word.size(), TokenType::CONSTANT});
                } else {
                    const auto next = text.find_first_not_of(" \t\r", index);
                    if (next != std::string_view::npos && text[next] == '(') {
                        tokens.push_back({start, word.size(), TokenType::FUNCTION});
                    }
                }
                continue;
            }
            const auto op = std::ranges::find_if(operators, [&](const std::string_view candidate) {
                return text.substr(index).starts_with(candidate);
            });
            if (op != operators.end()) {
                tokens.push_back({start, op->size(), TokenType::OPERATOR});
                index += op->size();
                continue;
            }
            if (std::string_view{"+-*/%&|^<>=!:.,;()[]{}~?@"}.contains(static_cast<char>(c))) {
                tokens.push_back({start, 1, TokenType::OPERATOR});
            }
            ++index;
        }
        return (commentDepth << commentShift) | stringState;
    }

}
