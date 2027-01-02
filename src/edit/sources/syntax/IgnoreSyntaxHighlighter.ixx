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

export module etabli.edit.sources.syntax_ignore;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class IgnoreSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::vector<std::string> &getFileNames() const override { return fileNames; }

        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    private:
        const std::string language{"Ignore"};
        const std::string lineComment{"#"};
        const std::vector<std::string> extensions{"gitignore", "lysaignore", "dockerignore", "npmignore", "ignore"};
        const std::vector<std::string> fileNames{".gitignore", ".lysaignore", ".dockerignore", ".npmignore", ".ignore"};

        static std::size_t scanCharacterClass(const std::string &line,
                                              std::size_t index,
                                              bool &unterminated);
    };

}
