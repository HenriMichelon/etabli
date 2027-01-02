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

module etabli.edit.sources.indentation_python;

namespace etabli::edit {

    bool PythonIndentationRules::shouldIndentAfter(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        if (content.empty()) {
            return false;
        }
        const auto last = content.back();
        return (last == ':') || (last == '(') || (last == '[') || (last == '{') || (last == '\\');
    }

    bool PythonIndentationRules::shouldOutdent(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return startsWithWord(content, "elif") || startsWithWord(content, "else") ||
               startsWithWord(content, "except") || startsWithWord(content, "finally") ||
               (!content.empty() && (std::string_view{"}])"}.find(content.front()) != std::string_view::npos));
    }

}
