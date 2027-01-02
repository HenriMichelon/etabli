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

module etabli.edit.sources.syntax_ignore;

namespace etabli::edit {

    std::size_t IgnoreSyntaxHighlighter::scanCharacterClass(const std::string &line,
                                                            const std::size_t index,
                                                            bool &unterminated) {
        const auto size = line.size();
        auto position = index + 1;
        unterminated = true;
        if ((position < size) && ((line[position] == '!') || (line[position] == '^'))) {
            position++;
        }
        if ((position < size) && (line[position] == ']')) {
            position++;
        }
        while (position < size) {
            if (line[position] == '\\') {
                position = std::min(position + 2, size);
                continue;
            }
            if (line[position] == ']') {
                position++;
                unterminated = false;
                break;
            }
            position++;
        }
        return position;
    }

    std::uint32_t IgnoreSyntaxHighlighter::tokenize(const std::string &line,
                                                    std::uint32_t,
                                                    std::vector<Token> &tokens) const {
        const auto size = line.size();
        if (size == 0) {
            return STATE_NONE;
        }

        if (line[0] == '#') {
            tokens.push_back({0, size, TokenType::COMMENT});
            return STATE_NONE;
        }

        auto index = std::size_t{0};
        if (line[0] == '!') {
            tokens.push_back({0, 1, TokenType::KEYWORD});
            index++;
        }

        while (index < size) {
            const auto c = line[index];
            if (c == '\\') {
                tokens.push_back({index, std::min(std::size_t{2}, size - index), TokenType::CONSTANT});
                index = std::min(index + 2, size);
                continue;
            }
            if (c == '[') {
                auto unterminated = false;
                const auto end = scanCharacterClass(line, index, unterminated);
                tokens.push_back({index, end - index, unterminated ? TokenType::ERROR : TokenType::BUILTIN});
                index = end;
                continue;
            }
            if ((c == '*') || (c == '?')) {
                auto end = index;
                while ((end < size) && (line[end] == c)) {
                    end++;
                }
                tokens.push_back({index, end - index, TokenType::BUILTIN});
                index = end;
                continue;
            }
            if (c == '/') {
                tokens.push_back({index, 1, TokenType::OPERATOR});
                index++;
                continue;
            }
            index++;
        }
        return STATE_NONE;
    }

}
