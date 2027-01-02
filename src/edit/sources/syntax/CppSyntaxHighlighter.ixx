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

export module etabli.edit.sources.syntax_cpp;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class CppSyntaxHighlighter : public SyntaxHighlighter {
    public:
        static constexpr std::size_t MAX_RAW_DELIMITER{16};

        CppSyntaxHighlighter();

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
            RAW_STRING = 3,
            STRING = 4,
            CHARACTER = 5,
            PREPROCESSOR = 6,
        };

        static constexpr std::uint32_t KIND_BITS{4};
        static constexpr std::uint32_t KIND_MASK{(1 << KIND_BITS) - 1};

        const std::string language{"C++"};
        const std::string lineComment{"//"};
        const std::vector<std::string> extensions{
            "cpp", "cxx", "cc", "c++", "cppm", "ixx", "mpp", "c", "hpp", "hxx", "hh", "h++", "h", "inl", "ipp", "tpp"};
        const std::set<std::string, std::less<>> keywords;
        const std::set<std::string, std::less<>> constants;
        const std::set<std::string, std::less<>> directives;
        std::set<std::string, std::less<>> types;
        std::set<std::string, std::less<>> builtins;

        static std::uint32_t makeState(const Continuation kind,
                                       const std::size_t data = 0) {
            return static_cast<std::uint32_t>(kind) | (static_cast<std::uint32_t>(data) << KIND_BITS);
        }

        static Continuation stateKind(const std::uint32_t state) {
            return static_cast<Continuation>(state & KIND_MASK);
        }

        static std::size_t stateData(const std::uint32_t state) { return state >> KIND_BITS; }

        static std::size_t scanNumber(const std::string &line,
                                      std::size_t index,
                                      bool &malformed);

        static std::size_t scanRawString(const std::string &line,
                                         std::size_t index,
                                         std::size_t &delimiterLength,
                                         bool &unterminated);

        static std::size_t scanRawStringEnd(const std::string &line,
                                            std::size_t index,
                                            std::size_t delimiterLength);

        std::size_t scanPreprocessor(const std::string &line,
                                     std::size_t index,
                                     std::vector<Token> &tokens) const;

        TokenType wordType(const std::string &line,
                           std::size_t start,
                           std::size_t end,
                           const std::string &previous) const;
    };

}
