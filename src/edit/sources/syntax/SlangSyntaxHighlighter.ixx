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

export module etabli.edit.sources.syntax_slang;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class SlangSyntaxHighlighter : public SyntaxHighlighter {
    public:
        SlangSyntaxHighlighter();

        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

        void addTypes(const std::vector<std::string> &names);

        void addBuiltins(const std::vector<std::string> &names);

    private:
        enum Continuation : std::uint32_t {
            NONE = 0,
            BLOCK_COMMENT = 1,
            LINE_COMMENT = 2,
            STRING = 3,
            CHARACTER = 4,
            PREPROCESSOR = 5,
        };

        static constexpr auto SEMANTIC_PREFIX{std::string_view{"SV_"}};

        const std::string language{"Slang"};
        const std::string lineComment{"//"};
        const std::vector<std::string> extensions{"slang", "inc"};
        const std::set<std::string, std::less<>> keywords;
        const std::set<std::string, std::less<>> constants;
        std::set<std::string, std::less<>> types;
        std::set<std::string, std::less<>> builtins;

        static std::size_t scanNumber(const std::string &line,
                                      std::size_t index,
                                      bool &malformed);

        static std::size_t scanAttribute(const std::string &line,
                                         std::size_t index,
                                         std::vector<Token> &tokens);

        static std::size_t scanPreprocessor(const std::string &line,
                                            std::size_t index,
                                            std::vector<Token> &tokens);

        TokenType wordType(const std::string &line,
                           std::size_t start,
                           std::size_t end,
                           const std::string &previous) const;
    };

}
