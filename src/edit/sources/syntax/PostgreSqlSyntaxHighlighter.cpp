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

module etabli.edit.sources.syntax_postgre_sql;

import std;
import etabli.edit.sources.syntax;

namespace etabli::edit {

    std::uint32_t PostgreSqlSyntaxHighlighter::tokenize(
        const std::string &line,
        const std::uint32_t state,
        std::vector<Token> &tokens) const {
        constexpr std::uint32_t quoteMask{3};
        constexpr std::uint32_t stringQuote{1};
        constexpr std::uint32_t escapeQuote{2};
        constexpr std::uint32_t identifierQuote{3};
        constexpr std::uint32_t dollarFlag{1u << 31};
        constexpr std::uint32_t bodyPending{1u << 30};
        static const std::set<std::string_view> keywords{
            "add",        "all",         "alter",     "and",       "any",       "as",           "asc",     "begin",
            "by",         "call",        "case",      "check",     "collate",   "column",       "commit",  "conflict",
            "constraint", "continue",    "copy",      "create",    "cross",     "declare",      "default", "delete",
            "desc",       "distinct",    "do",        "drop",      "else",      "elsif",        "end",     "exception",
            "execute",    "exists",      "exit",      "fetch",     "filter",    "for",          "foreign", "from",
            "full",       "function",    "grant",     "group",     "having",    "if",           "ilike",   "in",
            "index",      "inner",       "insert",    "intersect", "into",      "is",           "join",    "language",
            "lateral",    "left",        "like",      "limit",     "loop",      "materialized", "merge",   "not",
            "offset",     "on",          "only",      "or",        "order",     "outer",        "over",    "partition",
            "perform",    "primary",     "procedure", "raise",     "recursive", "references",   "replace", "return",
            "returning",  "returns",     "revoke",    "right",     "rollback",  "select",       "set",     "table",
            "then",       "transaction", "truncate",  "union",     "unique",    "update",       "using",   "values",
            "variadic",   "view",        "when",      "where",     "while",     "window",       "with"};
        static const std::set<std::string_view> types{
            "array",       "bigint",   "bigserial", "bit",    "bool",     "boolean",     "bytea",   "char", "character",
            "cidr",        "date",     "decimal",   "float",  "inet",     "int",         "int2",    "int4", "int8",
            "integer",     "interval", "json",      "jsonb",  "money",    "name",        "numeric", "oid",  "range",
            "real",        "record",   "regclass",  "serial", "smallint", "smallserial", "text",    "time", "timestamp",
            "timestamptz", "tsquery",  "tsvector",  "uuid",   "varchar",  "void",        "xml"};
        static constexpr auto operators = std::to_array<std::string_view>(
            {"->>", "#>>", "!~*", "::", ":=", "=>", "<=", ">=", "<>", "!=", "||", "->", "#>",
             "#-",  "@>",  "<@",  "?|", "?&", "&&", "~*", "!~", "@?", "@@", "<<", ">>", "^@"});
        static const std::regex number{
            R"((?:0[xX]_?[0-9A-Fa-f](?:_?[0-9A-Fa-f])*|0[oO]_?[0-7](?:_?[0-7])*|0[bB]_?[01](?:_?[01])*|(?:[0-9](?:_?[0-9])*(?:\.(?!\.)(?:[0-9](?:_?[0-9])*)?)?|\.[0-9](?:_?[0-9])*)(?:[eE][+-]?[0-9](?:_?[0-9])*)?))"};

        const auto text = std::string_view{line};
        const auto isIdentifierStart = [](const unsigned char c) {
            return c == '_' || c >= 128 || std::isalpha(c) != 0;
        };
        const auto isTagCharacter = [&](const unsigned char c) { return isIdentifierStart(c) || std::isdigit(c) != 0; };

        auto index = std::size_t{0};
        auto commentDepth = std::uint32_t{0};
        auto quoteState = std::uint32_t{0};
        auto pendingBody = false;
        auto dollar = std::string{};
        auto procedural = false;
        auto innerState = STATE_NONE;
        if ((state & dollarFlag) != 0) {
            const auto lock = std::lock_guard{stateMutex};
            const auto id = state & ~dollarFlag;
            if (id < dollarStates.size()) {
                std::tie(dollar, procedural, innerState) = dollarStates[id];
            }
        } else {
            commentDepth = (state & ~bodyPending) >> 2;
            quoteState = state & quoteMask;
            pendingBody = (state & bodyPending) != 0;
        }

        while (index < text.size()) {
            const auto start = index;
            if (!dollar.empty()) {
                const auto closing = text.find(dollar, index);
                const auto contentEnd = closing == std::string_view::npos ? text.size() : closing;
                if (procedural && contentEnd > start) {
                    const auto firstToken = tokens.size();
                    innerState = tokenize(line.substr(start, contentEnd - start), innerState, tokens);
                    for (auto i = firstToken; i < tokens.size(); ++i) {
                        tokens[i].start += start;
                    }
                } else if (contentEnd > start) {
                    tokens.push_back({start, contentEnd - start, TokenType::STRING});
                }
                index = contentEnd;
                if (closing != std::string_view::npos) {
                    tokens.push_back({index, dollar.size(), TokenType::STRING});
                    index += dollar.size();
                    dollar.clear();
                }
                continue;
            }

            if (commentDepth > 0 || (quoteState == STATE_NONE && text.substr(index).starts_with("/*"))) {
                if (commentDepth == 0) {
                    ++commentDepth;
                    index += 2;
                }
                while (index < text.size() && commentDepth > 0) {
                    if (text.substr(index).starts_with("/*")) {
                        if (commentDepth < ((bodyPending - 1) >> 2)) {
                            ++commentDepth;
                        }
                        index += 2;
                    } else if (text.substr(index).starts_with("*/")) {
                        --commentDepth;
                        index += 2;
                    } else {
                        ++index;
                    }
                }
                tokens.push_back({start, index - start, TokenType::COMMENT});
                continue;
            }
            if (quoteState == STATE_NONE && text.substr(index).starts_with("--")) {
                tokens.push_back({start, text.size() - start, TokenType::COMMENT});
                break;
            }

            const auto c = static_cast<unsigned char>(text[index]);
            const auto escapePrefix = (c == 'e' || c == 'E') && text.substr(index + 1).starts_with('\'');
            const auto unicodePrefix = (c == 'u' || c == 'U') && index + 2 < text.size() && text[index + 1] == '&' &&
                                       (text[index + 2] == '"' || text[index + 2] == '\'');
            if (quoteState != STATE_NONE || c == '\'' || c == '"' || escapePrefix || unicodePrefix) {
                pendingBody = false;
                if (quoteState == STATE_NONE) {
                    index += unicodePrefix ? 2 : (escapePrefix ? 1 : 0);
                    quoteState = text[index] == '"' ? identifierQuote : (escapePrefix ? escapeQuote : stringQuote);
                    ++index;
                }
                const auto quote = quoteState == identifierQuote ? '"' : '\'';

                while (index < text.size()) {
                    if (quoteState == escapeQuote && text[index] == '\\') {
                        index += std::min(std::size_t{2}, text.size() - index);
                    } else if (text[index++] == quote) {
                        if (index < text.size() && text[index] == quote) {
                            ++index;
                        } else {
                            quoteState = STATE_NONE;
                            break;
                        }
                    }
                }
                tokens.push_back({start, index - start, TokenType::STRING});
                continue;
            }
            if (std::isspace(c) != 0) {
                ++index;
                continue;
            }
            if (c == '$' && index + 1 < text.size()) {
                auto end = index + 1;
                if (std::isdigit(static_cast<unsigned char>(text[end])) != 0) {
                    do {
                        ++end;
                    } while (end < text.size() && std::isdigit(static_cast<unsigned char>(text[end])) != 0);
                    tokens.push_back({start, end - start, TokenType::BUILTIN});
                    index = end;
                    pendingBody = false;
                    continue;
                }
                while (end < text.size() && isTagCharacter(text[end])) {
                    ++end;
                }
                if (end < text.size() && text[end] == '$') {
                    index = end + 1;
                    dollar = text.substr(start, index - start);
                    procedural = pendingBody;
                    pendingBody = false;
                    innerState = STATE_NONE;
                    tokens.push_back({start, dollar.size(), TokenType::STRING});
                    continue;
                }
            }

            pendingBody = false;
            if (std::isdigit(c) != 0 || c == '.') {
                std::cmatch match;
                if (std::regex_search(
                        text.data() + index,
                        text.data() + text.size(),
                        match,
                        number,
                        std::regex_constants::match_continuous)) {
                    const auto length = static_cast<std::size_t>(match.length());
                    tokens.push_back({start, length, TokenType::NUMBER});
                    index += length;
                    continue;
                }
            }
            if (isIdentifierStart(c)) {
                do {
                    ++index;
                } while (index < text.size() && (isTagCharacter(text[index]) || text[index] == '$'));
                auto word = std::string{text.substr(start, index - start)};
                std::ranges::transform(word, word.begin(), [](const unsigned char ch) {
                    return static_cast<char>(std::tolower(ch));
                });
                if (keywords.contains(word)) {
                    tokens.push_back({start, word.size(), TokenType::KEYWORD});
                    pendingBody = word == "as" || word == "do";
                } else if (types.contains(word)) {
                    tokens.push_back({start, word.size(), TokenType::TYPE});
                } else if (
                    word == "true" || word == "false" || word == "null" || word == "current_date" ||
                    word == "current_timestamp" || word == "current_user") {
                    tokens.push_back({start, word.size(), TokenType::CONSTANT});
                } else {
                    const auto next = text.find_first_not_of(" \t\r", index);
                    if (next != std::string_view::npos && text[next] == '(') {
                        tokens.push_back({start, word.size(), TokenType::FUNCTION});
                    }
                }
                continue;
            }

            const auto op = std::ranges::find_if(operators, [&](const std::string_view candidate) {
                return text.substr(index).starts_with(candidate);
            });
            if (op != operators.end()) {
                tokens.push_back({start, op->size(), TokenType::OPERATOR});
                index += op->size();
                continue;
            }
            if (std::string_view{"+-*/%<>=!~^|&?:.,;()[]@"}.contains(static_cast<char>(c))) {
                tokens.push_back({start, 1, TokenType::OPERATOR});
            }
            ++index;
        }

        if (dollar.empty()) {
            return (pendingBody ? bodyPending : 0u) | (commentDepth << 2) | quoteState;
        }
        const auto lock = std::lock_guard{stateMutex};
        const auto key = std::tuple{dollar, procedural, innerState};
        if (const auto found = dollarStateIds.find(key); found != dollarStateIds.end()) {
            return dollarFlag | found->second;
        }
        const auto id = static_cast<std::uint32_t>(dollarStates.size());
        dollarStates.push_back(key);
        dollarStateIds.emplace(key, id);
        return dollarFlag | id;
    }

}
