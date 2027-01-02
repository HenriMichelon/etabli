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

export module etabli.edit.sources.syntax_cmake;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class CMakeSyntaxHighlighter : public SyntaxHighlighter {
    public:
        CMakeSyntaxHighlighter();

        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::vector<std::string> &getFileNames() const override { return fileNames; }

        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    private:
        enum Continuation : std::uint32_t {
            NONE = 0,
            BRACKET_COMMENT = 1,
            BRACKET_ARGUMENT = 2,
            QUOTED_ARGUMENT = 3,
        };

        static constexpr std::uint32_t KIND_BITS{2};
        static constexpr std::uint32_t KIND_MASK{(1 << KIND_BITS) - 1};

        const std::string language{"CMake"};
        const std::string lineComment{"#"};
        const std::vector<std::string> extensions{"cmake"};
        const std::vector<std::string> fileNames{"CMakeLists.txt"};
        const std::set<std::string, std::less<>> keywords;
        const std::set<std::string, std::less<>> commands;
        const std::set<std::string, std::less<>> conditions;
        const std::set<std::string, std::less<>> constants;

        static std::uint32_t makeState(const Continuation kind,
                                       const std::size_t data = 0) {
            return static_cast<std::uint32_t>(kind) | (static_cast<std::uint32_t>(data) << KIND_BITS);
        }

        static Continuation stateKind(const std::uint32_t state) {
            return static_cast<Continuation>(state & KIND_MASK);
        }

        static std::size_t stateData(const std::uint32_t state) { return state >> KIND_BITS; }

        static int bracketOpenAt(const std::string &line,
                                 std::size_t index);

        static std::size_t scanBracketEnd(const std::string &line,
                                          std::size_t index,
                                          std::size_t level);

        static std::size_t scanNumber(const std::string &line,
                                      std::size_t index,
                                      bool &malformed);

        static std::size_t scanReference(const std::string &line,
                                         std::size_t index);

        static std::size_t scanQuoted(const std::string &line,
                                      std::size_t index,
                                      bool continued,
                                      std::vector<Token> &tokens,
                                      bool &unterminated);

        TokenType wordType(const std::string &line,
                           std::size_t start,
                           std::size_t end) const;
    };

}
