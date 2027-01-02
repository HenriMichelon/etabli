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

export module etabli.edit.sources.syntax_json;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class JsonSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    private:
        const std::string language{"JSON"};
        const std::vector<std::string> extensions{"json"};

        static std::size_t scanString(const std::string &line,
                                      std::size_t index,
                                      bool &unterminated);

        static std::size_t scanNumber(const std::string &line,
                                      std::size_t index,
                                      bool &malformed);

        static bool isMemberName(const std::string &line,
                                 std::size_t index);
    };

}
