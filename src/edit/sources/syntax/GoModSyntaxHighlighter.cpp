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

module etabli.edit.sources.syntax_go_mod;

import std;
import etabli.edit.sources.syntax;

namespace etabli::edit {

    std::uint32_t GoModSyntaxHighlighter::tokenize(
        const std::string &line,
        std::uint32_t,
        std::vector<Token> &tokens) const {
        static const std::set<std::string_view> directives{
            "exclude",
            "go",
            "godebug",
            "ignore",
            "module",
            "replace",
            "require",
            "retract",
            "tool",
            "toolchain"};
        static const std::regex version{R"((?:go|v)?[0-9]+\.[0-9]+(?:\.[0-9]+)?[0-9A-Za-z.+-]*)"};
        const auto text = std::string_view{line};
        auto index = text.find_first_not_of(" \t\r");
        const auto first = index;
        while (index != std::string_view::npos) {
            const auto start = index;
            if (text.substr(index).starts_with("//")) {
                tokens.push_back({start, text.size() - start, TokenType::COMMENT});
                break;
            }

            auto type = TokenType::STRING;
            const auto c = text[index];
            if (c == '"') {
                auto unterminated = false;
                auto continued = false;
                index = scanString(line, index + 1, c, unterminated, continued);
                if (unterminated || continued) {
                    type = TokenType::ERROR;
                }
            } else if (c == '`') {
                const auto closing = text.find('`', index + 1);
                index = closing == std::string_view::npos ? text.size() : closing + 1;
                if (closing == std::string_view::npos) {
                    type = TokenType::ERROR;
                }
            } else if (text.substr(index).starts_with("=>")) {
                index += 2;
                type = TokenType::OPERATOR;
            } else if (std::string_view{"()[],="}.contains(c)) {
                ++index;
                type = TokenType::OPERATOR;
            } else {
                do {
                    ++index;
                } while (index < text.size() && !std::string_view{" \t\r()[],="}.contains(text[index]) &&
                         !text.substr(index).starts_with("//"));
                const auto word = text.substr(start, index - start);
                if (start == first && directives.contains(word)) {
                    type = TokenType::KEYWORD;
                } else if (std::regex_match(word.begin(), word.end(), version)) {
                    type = TokenType::NUMBER;
                }
            }
            tokens.push_back({start, index - start, type});
            index = text.find_first_not_of(" \t\r", index);
        }
        return STATE_NONE;
    }

}
