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

module etabli.edit.sources.indentation_cmake;

import etabli.edit.sources.indentation;
import etabli.edit.sources.syntax;
import etabli.edit.sources.syntax_cmake;
import etabli.utils;

namespace etabli::edit {
    bool CMakeIndentationRules::shouldIndentAfter(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        const auto command = to_lower(trimIndentationCode(content.substr(0, content.find('('))));
        constexpr auto blocks = std::array{"if", "elseif", "else", "foreach", "while", "function", "macro", "block"};
        if (std::ranges::find(blocks, command) != blocks.end() && content.contains('(')) {
            return true;
        }

        static const CMakeSyntaxHighlighter syntax;
        std::vector<Token> tokens;
        syntax.tokenize(std::string{content}, SyntaxHighlighter::STATE_NONE, tokens);
        auto parentheses = 0;
        for (const auto &token : tokens) {
            if (token.type == TokenType::OPERATOR) {
                for (const auto character : content.substr(token.start, token.length)) {
                    parentheses += (character == '(') - (character == ')');
                }
            }
        }
        return parentheses > 0;
    }

    bool CMakeIndentationRules::shouldOutdent(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        const auto command = to_lower(trimIndentationCode(content.substr(0, content.find('('))));
        constexpr auto blocks = std::array{"elseif",
                                           "else",
                                           "endif",
                                           "endforeach",
                                           "endwhile",
                                           "endfunction",
                                           "endmacro",
                                           "endblock"};
        return content.starts_with(')') || std::ranges::find(blocks, command) != blocks.end();
    }
}
