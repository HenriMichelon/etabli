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

export module etabli.edit.sources.syntax_dox;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class DoxSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const BlockComment &getBlockComment() const override { return blockComment; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    private:
        enum Mode : std::uint32_t {
            NONE = 0,
            CODE = 1,
            VERBATIM = 2,
            FENCED = 3,
        };

        static constexpr std::uint32_t MODE_BITS{2};
        static constexpr std::uint32_t MODE_MASK{(1 << MODE_BITS) - 1};
        static constexpr std::uint32_t COMMENT_BIT{1 << MODE_BITS};
        static constexpr std::uint32_t DATA_SHIFT{MODE_BITS + 1};
        static constexpr std::size_t MIN_FENCE_LENGTH{3};

        const std::string language{"Doxygen"};
        const std::vector<std::string> extensions{"dox"};
        const BlockComment blockComment{"/*", "*/"};

        static std::uint32_t makeState(const Mode mode,
                                       const bool inComment,
                                       const std::size_t data = 0) {
            return static_cast<std::uint32_t>(mode) | (inComment ? COMMENT_BIT : 0u) |
                   (static_cast<std::uint32_t>(data) << DATA_SHIFT);
        }

        static Mode stateMode(const std::uint32_t state) { return static_cast<Mode>(state & MODE_MASK); }

        static bool stateInComment(const std::uint32_t state) { return (state & COMMENT_BIT) != 0; }

        static std::size_t stateData(const std::uint32_t state) { return state >> DATA_SHIFT; }

        static std::uint32_t continueLiteralBlock(const std::string &line,
                                                  Mode mode,
                                                  bool inComment,
                                                  std::vector<Token> &tokens);

        static std::uint32_t continueFence(const std::string &line,
                                           std::uint32_t state,
                                           std::vector<Token> &tokens);

        static std::size_t scanLink(const std::string &line,
                                    std::size_t index,
                                    std::size_t end,
                                    std::vector<Token> &tokens);

        static void scanDocContent(const std::string &line,
                                   std::size_t start,
                                   std::size_t end,
                                   std::vector<Token> &tokens,
                                   Mode &mode,
                                   std::size_t &data);
    };

}
