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

export module etabli.edit.sources.syntax;

import std;

export namespace etabli::edit {

    enum class TokenType {
        TEXT,
        KEYWORD,
        TYPE,
        BUILTIN,
        CONSTANT,
        NUMBER,
        STRING,
        COMMENT,
        OPERATOR,
        FUNCTION,
        PREPROCESSOR,
        ERROR,
    };

    struct Token {
        std::size_t start{0};
        std::size_t length{0};
        TokenType type{TokenType::TEXT};
    };

    struct BlockComment {
        std::string open;
        std::string close;
    };

    struct FoldRange {
        std::size_t first{0};
        std::size_t last{0};
        bool operator==(const FoldRange &) const = default;
    };

    class SyntaxHighlighter {
    public:
        static constexpr std::uint32_t STATE_NONE{0};

        virtual ~SyntaxHighlighter() = default;

        virtual const std::string &getLanguage() const = 0;

        virtual const std::vector<std::string> &getFileExtensions() const = 0;

        virtual const std::vector<std::string> &getFileNames() const;

        virtual std::uint32_t tokenize(const std::string &line,
                                       std::uint32_t state,
                                       std::vector<Token> &tokens) const = 0;

        virtual const std::string &getLineComment() const;

        virtual const BlockComment &getBlockComment() const;

        virtual std::vector<FoldRange> foldingRanges(const std::vector<std::string> &lines,
                                                     std::span<const std::span<const Token>> tokens) const;

        bool matches(const std::string &filePath) const;

    protected:
        static std::size_t scanString(const std::string &line,
                                      std::size_t index,
                                      char quote,
                                      bool &unterminated,
                                      bool &continued);
    };

}
