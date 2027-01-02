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

module etabli.edit.sources.indentation_go;

import std;
import etabli.edit.sources.indentation;

namespace etabli::edit {

    bool GoIndentationRules::shouldIndentAfter(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return content.ends_with('{') || content.ends_with('(') || content.ends_with('[') ||
               (content.ends_with(':') && (startsWithWord(content, "case") ||
                                           trimIndentationCode(content.substr(0, content.size() - 1)) == "default"));
    }

    bool GoIndentationRules::shouldOutdent(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return shouldOutdentBrackets(content) ||
               (content.ends_with(':') && (startsWithWord(content, "case") ||
                                           trimIndentationCode(content.substr(0, content.size() - 1)) == "default"));
    }

}
