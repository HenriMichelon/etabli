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

module etabli.edit.sources.syntax_env;

import std;
import etabli.edit.sources.syntax;

namespace etabli::edit {

    std::uint32_t EnvSyntaxHighlighter::tokenize(
        const std::string &line,
        const std::uint32_t state,
        std::vector<Token> &tokens) const {
        constexpr auto whitespace = " \t\r";
        auto valueStart = std::size_t{0};
        auto quote = static_cast<char>(state);
        auto start = line.find_first_not_of(whitespace);
        if (state == STATE_NONE) {
            if (start == std::string::npos) {
                return STATE_NONE;
            }
            if (line[start] == '#') {
                tokens.push_back({start, line.size() - start, TokenType::COMMENT});
                return STATE_NONE;
            }

            auto nameStart = start;
            if (line.compare(start, 6, "export") == 0 && start + 6 < line.size() &&
                std::string_view{whitespace}.contains(line[start + 6])) {
                nameStart = line.find_first_not_of(whitespace, start + 6);
            }
            if (nameStart == std::string::npos) {
                return STATE_NONE;
            }

            constexpr auto nameCharacters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-";
            const auto nameEnd = line.find_first_not_of(nameCharacters, nameStart);
            const auto equals = line.find_first_not_of(whitespace, nameEnd);
            if (nameEnd == nameStart || equals == std::string::npos || line[equals] != '=') {
                return STATE_NONE;
            }
            if (nameStart != start) {
                tokens.push_back({start, 6, TokenType::KEYWORD});
            }
            tokens.push_back({nameStart, nameEnd - nameStart, TokenType::CONSTANT});
            tokens.push_back({equals, 1, TokenType::OPERATOR});

            valueStart = line.find_first_not_of(whitespace, equals + 1);
            if (valueStart == std::string::npos) {
                return STATE_NONE;
            }
            quote = line[valueStart];
            if (quote != '\'' && quote != '"' && quote != '`') {
                const auto comment = line.find('#', valueStart);
                if (comment != valueStart) {
                    const auto valueEnd = line.find_last_not_of(
                        whitespace,
                        comment == std::string::npos ? comment : comment - 1);
                    tokens.push_back({valueStart, valueEnd + 1 - valueStart, TokenType::STRING});
                }
                if (comment != std::string::npos) {
                    tokens.push_back({comment, line.size() - comment, TokenType::COMMENT});
                }
                return STATE_NONE;
            }
        }

        auto unterminated = false;
        auto continued = false;
        const auto scanStart = state == STATE_NONE ? valueStart + 1 : valueStart;
        const auto end = scanString(line, scanStart, quote, unterminated, continued);
        if (end > valueStart) {
            tokens.push_back({valueStart, end - valueStart, TokenType::STRING});
        }
        if (unterminated || continued) {
            return static_cast<std::uint32_t>(quote);
        }
        start = line.find_first_not_of(whitespace, end);
        if (start != std::string::npos && line[start] == '#') {
            tokens.push_back({start, line.size() - start, TokenType::COMMENT});
        }
        return STATE_NONE;
    }

}
