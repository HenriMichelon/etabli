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

export module etabli.edit.sources.indentation;

import std;

export namespace etabli::edit {

    class IndentationRules {
    public:
        virtual ~IndentationRules() = default;

        virtual const std::string &getLanguage() const = 0;

        virtual bool shouldIndentAfter(std::string_view code) const = 0;

        virtual bool shouldOutdent(std::string_view code) const = 0;

    protected:
        static bool isWordChar(char c);
        static bool startsWithWord(std::string_view text,
                                   std::string_view word);
        static bool shouldIndentAfterCStyle(std::string_view code,
                                            bool slang);
        static bool shouldOutdentBrackets(std::string_view code);
    };

    inline std::string_view trimIndentationCode(std::string_view code) {
        const auto first = code.find_first_not_of(" \t\r\n\v\f");
        if (first == std::string_view::npos) {
            return {};
        }
        return code.substr(first, code.find_last_not_of(" \t\r\n\v\f") - first + 1);
    }
}
