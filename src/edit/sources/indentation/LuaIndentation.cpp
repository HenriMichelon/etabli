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

module etabli.edit.sources.indentation_lua;

namespace etabli::edit {

    bool LuaIndentationRules::endsWithWord(const std::string_view text,
                                           const std::string_view word) {
        if (!text.ends_with(word)) {
            return false;
        }
        const auto start = text.size() - word.size();
        return (start == 0) || !isWordChar(text[start - 1]);
    }

    bool LuaIndentationRules::containsWord(const std::string_view text,
                                           const std::string_view word) {
        auto position = text.find(word);
        while (position != std::string_view::npos) {
            const auto before = (position == 0) || !isWordChar(text[position - 1]);
            const auto end = position + word.size();
            const auto after = (end == text.size()) || !isWordChar(text[end]);
            if (before && after) {
                return true;
            }
            position = text.find(word, position + 1);
        }
        return false;
    }

    bool LuaIndentationRules::shouldIndentAfter(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        if (content.empty()) {
            return false;
        }
        const auto last = content.back();
        if ((last == '{') || (last == '(') || (last == '[')) {
            return true;
        }
        if (endsWithWord(content, "end") || startsWithWord(content, "until")) {
            return false;
        }
        if (endsWithWord(content, "then") || endsWithWord(content, "do") || (content == "repeat") ||
            (content == "else") || containsWord(content, "function")) {
            return true;
        }
        return std::string_view{"=+-*/%^#&|~<>,."}.find(last) != std::string_view::npos;
    }

    bool LuaIndentationRules::shouldOutdent(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return startsWithWord(content, "end") || startsWithWord(content, "until") || startsWithWord(content, "else") ||
               startsWithWord(content, "elseif") ||
               (!content.empty() && (std::string_view{"}])"}.find(content.front()) != std::string_view::npos));
    }

}
