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

export module etabli.syntax_highlighters;
import std;
import etabli.syntax;
export namespace etabli {
    struct ScriptShebang {
        std::string_view language;
        std::string_view program;
        std::string_view argument;
    };

    class SyntaxHighlighters {
    public:
        static std::map<std::string, std::string> extensionAssociations;

        static std::map<std::string, std::string> fileNameAssociations;

        static void add(const std::shared_ptr<SyntaxHighlighter> &highlighter);

        static void remove(const std::string &language);

        static std::shared_ptr<SyntaxHighlighter> byLanguage(const std::string &language);

        static std::shared_ptr<SyntaxHighlighter> byFileName(
            const std::string &fileName,
            std::string_view firstLine = {});

        static std::optional<ScriptShebang> scriptShebang(std::string_view firstLine);

        static std::vector<std::string> getLanguages();

        static const std::vector<std::shared_ptr<SyntaxHighlighter>> &getAll() { return registry(); }

    private:
        static std::vector<std::shared_ptr<SyntaxHighlighter>> &registry();
    };

}
