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

export module etabli.edit.sources.text_search;

import std;
import etabli.utils;

export namespace etabli::edit {
    struct TextMatch {
        std::size_t offset;
        std::size_t length;
        std::string replacement;
    };

    struct TextSearchDocument {
        std::filesystem::path path;
        std::string text;
        std::optional<std::size_t> revision;
        std::optional<std::string> disk;
    };

    struct TextSearchOccurrence {
        std::shared_ptr<const TextSearchDocument> document;
        TextMatch match;
        std::string before;
        std::string after;
    };

    class TextSearch {
    public:
        TextSearch(
            std::string_view query,
            bool matchCase,
            bool wholeWord,
            bool regex)
            : term{matchCase ? std::string{query} : to_lower(query)},
              matchCase{matchCase},
              wholeWord{wholeWord} {
            if (regex) {
                auto flags = []<typename Regex> {
                    if constexpr (requires { Regex::multiline; }) {
                        return Regex::ECMAScript | Regex::multiline;
                    } else {
                        return Regex::ECMAScript;
                    }
                }.operator()<std::regex>();
                if (!matchCase) {
                    flags |= std::regex::icase;
                }
                expression.emplace(query.begin(), query.end(), flags);
            }
        }

        template <typename Visit>
        void find(
            std::string_view text,
            const std::optional<std::string> &replacement,
            Visit visit,
            std::stop_token stop = {}) const {
            if (term.empty() || stop.stop_requested()) {
                return;
            }
            if (expression) {
                for (std::cregex_iterator it{text.data(), text.data() + text.size(), *expression};
                     it != std::cregex_iterator{} && !stop.stop_requested();
                     ++it) {
                    const auto from = static_cast<std::size_t>(it->position());
                    const auto length = static_cast<std::size_t>(it->length());
                    if (accepts(text, from, from + length) &&
                        !visit(TextMatch{from, length, replacement ? it->format(*replacement) : std::string{}})) {
                        return;
                    }
                }
                return;
            }

            const auto folded = matchCase ? std::string{} : to_lower(text);
            const auto haystack = matchCase ? text : std::string_view{folded};
            std::size_t offset = 0;
            for (auto from = haystack.find(term, offset); from != std::string_view::npos && !stop.stop_requested();
                 from = haystack.find(term, offset)) {
                const auto to = from + term.size();
                offset = from + 1;
                if (accepts(text, from, to)) {
                    if (!visit(TextMatch{from, term.size(), replacement.value_or(std::string{})})) {
                        return;
                    }
                    offset = to;
                }
            }
        }

        static bool beginsCharacter(
            const std::string_view text,
            const std::size_t offset) {
            return offset == text.size() || (static_cast<unsigned char>(text[offset]) & 0xC0) != 0x80;
        }

    private:
        std::string term;
        bool matchCase;
        bool wholeWord;
        std::optional<std::regex> expression;

        static bool wordByte(const unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; }

        bool accepts(
            const std::string_view text,
            const std::size_t from,
            const std::size_t to) const {
            return beginsCharacter(text, from) && beginsCharacter(text, to) &&
                   (!wholeWord ||
                    ((from == 0 || !wordByte(text[from - 1])) && (to == text.size() || !wordByte(text[to]))));
        }
    };
}
