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

export module etabli.edit.sources.syntax_markdown;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class MarkdownSyntaxHighlighter : public SyntaxHighlighter {
    public:
        static constexpr std::size_t MAX_HEADING_LEVEL{6};
        static constexpr std::size_t MIN_FENCE_LENGTH{3};
        static constexpr std::size_t MAX_EMPHASIS_LENGTH{3};

        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    private:
        enum Continuation : std::uint32_t {
            NONE = 0,
            FENCED_CODE = 1,
            HTML_COMMENT = 2,
        };

        static constexpr std::uint32_t KIND_BITS{2};
        static constexpr std::uint32_t KIND_MASK{(1 << KIND_BITS) - 1};

        const std::string language{"Markdown"};
        const std::vector<std::string> extensions{"md", "markdown", "mdown", "mkd", "mkdn"};

        static std::uint32_t makeState(const Continuation kind,
                                       const std::size_t data = 0) {
            return static_cast<std::uint32_t>(kind) | (static_cast<std::uint32_t>(data) << KIND_BITS);
        }

        static Continuation stateKind(const std::uint32_t state) {
            return static_cast<Continuation>(state & KIND_MASK);
        }

        static std::size_t stateData(const std::uint32_t state) { return state >> KIND_BITS; }

        static std::uint32_t continueFence(const std::string &line,
                                           std::uint32_t state,
                                           std::vector<Token> &tokens);

        static std::size_t scanBlockPrefix(const std::string &line,
                                           std::size_t index,
                                           std::vector<Token> &tokens,
                                           std::uint32_t &state);

        static std::uint32_t scanInline(const std::string &line,
                                        std::size_t index,
                                        std::vector<Token> &tokens);

        static std::size_t scanCode(const std::string &line,
                                    std::size_t index,
                                    std::vector<Token> &tokens);

        static std::size_t scanAngle(const std::string &line,
                                     std::size_t index,
                                     std::vector<Token> &tokens);

        static std::size_t scanLink(const std::string &line,
                                    std::size_t index,
                                    std::vector<Token> &tokens);

        static std::size_t scanEmphasis(const std::string &line,
                                        std::size_t index,
                                        std::vector<Token> &tokens);
    };

}
