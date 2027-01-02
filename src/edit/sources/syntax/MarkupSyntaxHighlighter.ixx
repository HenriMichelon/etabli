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

export module etabli.edit.sources.syntax_markup;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class MarkupSyntaxHighlighter : public SyntaxHighlighter {
    public:
        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    protected:
        enum Mode : std::uint32_t {
            CONTENT = 0,
            COMMENT = 1,
            CDATA = 2,
            TAG = 3,
        };

    private:
        static std::size_t scanComment(const std::string &line,
                                       std::size_t index,
                                       std::vector<Token> &tokens,
                                       Mode &mode);

        static std::size_t scanCData(const std::string &line,
                                     std::size_t index,
                                     std::vector<Token> &tokens,
                                     Mode &mode);

        static std::size_t scanTagBody(const std::string &line,
                                       std::size_t index,
                                       std::vector<Token> &tokens,
                                       Mode &mode);

        static std::size_t scanContent(const std::string &line,
                                       std::size_t index,
                                       std::vector<Token> &tokens,
                                       Mode &mode);
    };

}
