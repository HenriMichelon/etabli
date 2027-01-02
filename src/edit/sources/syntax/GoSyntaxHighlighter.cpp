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

module etabli.edit.sources.syntax_go;

import std;
import etabli.edit.sources.syntax;

namespace etabli::edit {

    std::uint32_t GoSyntaxHighlighter::tokenize(
        const std::string &line,
        std::uint32_t state,
        std::vector<Token> &tokens) const {
        constexpr std::uint32_t blockComment{1};
        constexpr std::uint32_t rawString{2};
        static const std::set<std::string_view> keywords{
            "break", "case",   "chan",   "const",  "continue", "default", "defer",     "else", "fallthrough",
            "for",   "func",   "go",     "goto",   "if",       "import",  "interface", "map",  "package",
            "range", "return", "select", "struct", "switch",   "type",    "var"};
        static const std::set<std::string_view> types{
            "any",     "bool",  "byte",   "comparable", "complex64", "complex128", "error", "float32",
            "float64", "int",   "int8",   "int16",      "int32",     "int64",      "rune",  "string",
            "uint",    "uint8", "uint16", "uint32",     "uint64",    "uintptr"};
        static const std::set<std::string_view> builtins{
            "append",
            "cap",
            "clear",
            "close",
            "complex",
            "copy",
            "delete",
            "imag",
            "len",
            "make",
            "max",
            "min",
            "new",
            "panic",
            "print",
            "println",
            "real",
            "recover"};
        static const std::set<std::string_view> constants{"false", "iota", "nil", "true"};
        static const std::regex number{
            R"((?:0[xX](?:_?[0-9a-fA-F][0-9a-fA-F_]*(?:\.[0-9a-fA-F_]*)?|\.[0-9a-fA-F_]+)(?:[pP][+-]?[0-9][0-9_]*)?|0[bB]_?[01][01_]*|0[oO]_?[0-7][0-7_]*|(?:[0-9][0-9_]*(?:\.[0-9_]*)?|\.[0-9][0-9_]*)(?:[eE][+-]?[0-9][0-9_]*)?)i?)"};
        const auto text = std::string_view{line};
        const auto isIdentifierChar = [](const unsigned char c) {
            return c == '_' || c >= 128 || std::isalnum(c) != 0;
        };
        auto index = std::size_t{0};
        while (index < text.size()) {
            const auto start = index;
            if (state == blockComment || text.substr(index).starts_with("/*")) {
                const auto closing = text.find("*/", index + (state == blockComment ? 0 : 2));
                index = closing == std::string_view::npos ? text.size() : closing + 2;
                tokens.push_back({start, index - start, TokenType::COMMENT});
                if (closing == std::string_view::npos) {
                    return blockComment;
                }
                state = STATE_NONE;
                continue;
            }

            const auto c = static_cast<unsigned char>(text[index]);
            if (state == rawString || c == '`') {
                const auto closing = text.find('`', index + (state == rawString ? 0 : 1));
                index = closing == std::string_view::npos ? text.size() : closing + 1;
                tokens.push_back({start, index - start, TokenType::STRING});
                if (closing == std::string_view::npos) {
                    return rawString;
                }
                state = STATE_NONE;
                continue;
            }
            if (text.substr(index).starts_with("//")) {
                tokens.push_back({start, text.size() - start, TokenType::COMMENT});
                break;
            }
            if (c == '"' || c == '\'') {
                auto unterminated = false;
                auto continued = false;
                index = scanString(line, index + 1, static_cast<char>(c), unterminated, continued);
                tokens.push_back(
                    {start, index - start, unterminated || continued ? TokenType::ERROR : TokenType::STRING});
                continue;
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
            if (isIdentifierChar(c)) {
                do {
                    ++index;
                } while (index < text.size() && isIdentifierChar(static_cast<unsigned char>(text[index])));
                const auto word = text.substr(start, index - start);
                auto type = TokenType::TEXT;
                if (keywords.contains(word)) {
                    type = TokenType::KEYWORD;
                } else if (types.contains(word)) {
                    type = TokenType::TYPE;
                } else if (builtins.contains(word)) {
                    type = TokenType::BUILTIN;
                } else if (constants.contains(word)) {
                    type = TokenType::CONSTANT;
                }
                if (type != TokenType::TEXT) {
                    tokens.push_back({start, index - start, type});
                }
                continue;
            }
            if (std::string_view{"+-*/%&|^<>=!:.,;()[]{}~"}.contains(static_cast<char>(c))) {
                tokens.push_back({start, 1, TokenType::OPERATOR});
            }
            ++index;
        }
        return state;
    }

}
