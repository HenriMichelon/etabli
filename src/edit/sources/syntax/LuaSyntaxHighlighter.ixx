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

export module etabli.edit.sources.syntax_lua;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class LuaSyntaxHighlighter : public SyntaxHighlighter {
    public:
        LuaSyntaxHighlighter();

        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

        void addBuiltins(const std::vector<std::string> &names);

    private:
        enum LongBracket : std::uint32_t {
            LONG_STRING = 0,
            LONG_COMMENT = 1,
        };

        const std::string language{"Lua"};
        const std::string lineComment{"--"};
        const std::vector<std::string> extensions{"lua"};
        const std::set<std::string, std::less<>> keywords;
        const std::set<std::string, std::less<>> constants;
        std::set<std::string, std::less<>> builtins;

        static std::uint32_t makeState(LongBracket kind,
                                       std::size_t level) {
            return static_cast<std::uint32_t>((level + 1) << 1) | kind;
        }

        static LongBracket stateKind(const std::uint32_t state) { return static_cast<LongBracket>(state & 1); }

        static std::size_t stateLevel(const std::uint32_t state) { return (state >> 1) - 1; }

        static int longBracketAt(const std::string &line,
                                 std::size_t index);

        static std::size_t scanNumber(const std::string &line,
                                      std::size_t index,
                                      bool &malformed);

        static std::size_t scanShortString(const std::string &line,
                                           std::size_t index,
                                           bool &unterminated);

        static std::size_t scanLongBracket(const std::string &line,
                                           std::size_t index,
                                           std::size_t level);

        TokenType wordType(const std::string &line,
                           std::size_t start,
                           std::size_t end,
                           const std::string &previous) const;
    };

}
