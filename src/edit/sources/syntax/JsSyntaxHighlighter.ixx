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

export module etabli.edit.sources.syntax_js;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class JsSyntaxHighlighter : public SyntaxHighlighter {
    public:
        JsSyntaxHighlighter();

        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

        void addBuiltins(const std::vector<std::string> &names);

    private:
        enum Continuation : std::uint32_t {
            NONE = 0,
            BLOCK_COMMENT = 1,
            STRING_DOUBLE = 2,
            STRING_SINGLE = 3,
            TEMPLATE = 4,
        };

        static constexpr std::uint32_t KIND_BITS{3};
        static constexpr std::uint32_t KIND_MASK{(1 << KIND_BITS) - 1};

        const std::string language{"JavaScript"};
        const std::string lineComment{"//"};
        const std::vector<std::string> extensions{"js", "mjs", "cjs"};
        const std::set<std::string, std::less<>> keywords;
        const std::set<std::string, std::less<>> constants;
        std::set<std::string, std::less<>> builtins;

        static std::uint32_t makeState(const Continuation kind) { return static_cast<std::uint32_t>(kind); }

        static Continuation stateKind(const std::uint32_t state) {
            return static_cast<Continuation>(state & KIND_MASK);
        }

        static std::size_t scanNumber(const std::string &line,
                                      std::size_t index,
                                      bool &malformed);

        static std::size_t scanString(const std::string &line,
                                      std::size_t index,
                                      char quote,
                                      bool &unterminated,
                                      bool &continued);

        static std::size_t scanTemplate(const std::string &line,
                                        std::size_t index,
                                        bool &unterminated);

        static std::size_t scanRegex(const std::string &line,
                                     std::size_t index,
                                     bool &unterminated);

        TokenType wordType(const std::string &line,
                           std::size_t start,
                           std::size_t end,
                           const std::string &previous) const;
    };

}
