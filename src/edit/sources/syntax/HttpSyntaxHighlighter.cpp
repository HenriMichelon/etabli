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

module etabli.edit.sources.syntax_http;

import std;
import etabli.edit.sources.syntax;
import etabli.edit.sources.syntax_json;
import etabli.locale;

namespace etabli::edit {
    namespace {
        constexpr std::string_view whitespace{" \t\r"};
        constexpr std::string_view digits{"0123456789"};
        constexpr std::array<std::string_view, 7> methods{"GET", "HEAD", "POST", "PUT", "PATCH", "DELETE", "OPTIONS"};
        constexpr std::uint32_t headersState{1};
        constexpr std::uint32_t bodyState{2};

        void addToken(
            std::vector<Token> &tokens,
            std::size_t start,
            std::size_t end,
            TokenType type) {
            if (start < end) {
                tokens.push_back({start, end - start, type});
            }
        }

        bool tokenizeRequest(
            std::string_view line,
            std::size_t start,
            std::vector<Token> &tokens) {
            const auto methodEnd = std::min(line.find_first_of(whitespace, start), line.size());
            if (std::ranges::find(methods, line.substr(start, methodEnd - start)) == methods.end()) {
                return false;
            }
            addToken(tokens, start, methodEnd, TokenType::KEYWORD);
            const auto url = line.find_first_not_of(whitespace, methodEnd);
            addToken(tokens, url, line.size(), TokenType::STRING);
            return true;
        }

        void tokenizeHeader(
            std::string_view line,
            std::size_t start,
            std::vector<Token> &tokens) {
            const auto colon = line.find(':', start);
            if (colon == std::string_view::npos || colon == start || line.find_first_of(whitespace, start) < colon) {
                return;
            }
            addToken(tokens, start, colon, TokenType::TYPE);
            addToken(tokens, colon, colon + 1, TokenType::OPERATOR);
            addToken(tokens, line.find_first_not_of(whitespace, colon + 1), line.size(), TokenType::STRING);
        }

        TokenType statusType(char category) {
            switch (category) {
            case '2':
                return TokenType::STRING;
            case '3':
                return TokenType::BUILTIN;
            case '4':
                return TokenType::CONSTANT;
            case '5':
                return TokenType::ERROR;
            default:
                return TokenType::NUMBER;
            }
        }

        void tokenizeStatus(
            std::string_view line,
            std::size_t start,
            std::vector<Token> &tokens) {
            const auto versionEnd = std::min(line.find_first_of(whitespace, start), line.size());
            addToken(tokens, start, versionEnd, TokenType::KEYWORD);
            const auto status = line.find_first_not_of(whitespace, versionEnd);
            if (status == std::string_view::npos ||
                std::min(line.find_first_not_of(digits, status), line.size()) - status != 3) {
                return;
            }
            addToken(tokens, status, status + 3, statusType(line[status]));
            if (line.substr(start, versionEnd - start) == "HTTP" && line.ends_with(" ms")) {
                const auto durationEnd = line.size() - 3;
                const auto space = line.rfind(' ', durationEnd - 1);
                if (space != std::string_view::npos && space >= status + 3 &&
                    line.find_first_not_of(digits, space + 1) == durationEnd) {
                    addToken(tokens, space + 1, durationEnd, TokenType::NUMBER);
                }
            }
        }

        std::vector<Token> variableTokens(std::string_view line) {
            std::vector<Token> variables;
            for (auto start = line.find("{{"); start != std::string_view::npos;) {
                const auto end = line.find("}}", start + 2);
                if (end == std::string_view::npos) {
                    addToken(variables, start, line.size(), TokenType::ERROR);
                    break;
                }
                addToken(variables, start, end + 2, TokenType::BUILTIN);
                start = line.find("{{", end + 2);
            }
            return variables;
        }

        void overlayVariables(
            std::vector<Token> &tokens,
            std::span<const Token> variables) {
            if (variables.empty()) {
                return;
            }
            auto base = std::move(tokens);
            tokens.clear();
            tokens.reserve(base.size() + variables.size());
            auto variable = variables.begin();
            std::size_t coveredUntil{};
            for (const auto &token : base) {
                auto start = std::max(token.start, coveredUntil);
                const auto end = token.start + token.length;
                while (variable != variables.end() && variable->start < end) {
                    addToken(tokens, start, variable->start, token.type);
                    tokens.push_back(*variable);
                    coveredUntil = variable->start + variable->length;
                    start = coveredUntil;
                    ++variable;
                }
                addToken(tokens, start, end, token.type);
            }
            tokens.insert(tokens.end(), variable, variables.end());
        }
    }

    std::uint32_t HttpSyntaxHighlighter::tokenize(
        const std::string &line,
        std::uint32_t state,
        std::vector<Token> &tokens) const {
        if (log) {
            tokenizeLog(line, state, tokens);
            return state + 1;
        }
        if (line == "###" || line.starts_with("### ")) {
            addToken(tokens, 0, line.size(), TokenType::PREPROCESSOR);
            return STATE_NONE;
        }

        const auto start = line.find_first_not_of(whitespace);
        if (start == std::string::npos) {
            return state == headersState ? bodyState : state;
        }
        if (state == bodyState) {
            const auto variables = variableTokens(line);
            if (variables.empty()) {
                json.tokenize(line, STATE_NONE, tokens);
            } else {
                auto masked = line;
                for (const auto &variable : variables) {
                    masked.replace(variable.start, variable.length, variable.length, ' ');
                    masked[variable.start] = '0';
                }
                json.tokenize(masked, STATE_NONE, tokens);
                overlayVariables(tokens, variables);
            }
            return bodyState;
        }

        if (state == headersState) {
            tokenizeHeader(line, start, tokens);
        } else if (line[start] == '#' || std::string_view{line}.substr(start).starts_with("//")) {
            if (std::string_view{line}.substr(start).starts_with("# @name ")) {
                addToken(tokens, start, start + 1, TokenType::COMMENT);
                addToken(tokens, start + 2, start + 7, TokenType::PREPROCESSOR);
                addToken(tokens, line.find_first_not_of(whitespace, start + 8), line.size(), TokenType::CONSTANT);
            } else {
                addToken(tokens, start, line.size(), TokenType::COMMENT);
            }
            return state;
        } else if (line[start] == '@') {
            const auto equals = line.find('=', start + 1);
            const auto nameEnd = std::min(line.find_first_of(" \t\r=", start + 1), line.size());
            addToken(tokens, start, nameEnd, TokenType::CONSTANT);
            if (equals != std::string::npos) {
                addToken(tokens, equals, equals + 1, TokenType::OPERATOR);
                addToken(tokens, line.find_first_not_of(whitespace, equals + 1), line.size(), TokenType::STRING);
            }
        } else if (tokenizeRequest(line, start, tokens)) {
            state = headersState;
        }

        overlayVariables(tokens, variableTokens(line));
        return state;
    }

    void HttpSyntaxHighlighter::tokenizeLog(
        const std::string &line,
        std::size_t lineNumber,
        std::vector<Token> &tokens) const {
        if (log->firstBodyLine && lineNumber >= *log->firstBodyLine) {
            if (log->jsonBody) {
                json.tokenize(line, STATE_NONE, tokens);
            }
            return;
        }

        const auto start = line.find_first_not_of(whitespace);
        if (start == std::string::npos) {
            return;
        }
        const auto content = std::string_view{line}.substr(start);
        if (content.starts_with("HTTP ") || content.starts_with("HTTP/")) {
            tokenizeStatus(line, start, tokens);
        } else if (content.starts_with(_T("rest_error") + ": ")) {
            addToken(tokens, start, line.size(), TokenType::ERROR);
        } else if (lineNumber == 0 && tokenizeRequest(line, start, tokens)) {
            overlayVariables(tokens, variableTokens(line));
        } else {
            tokenizeHeader(line, start, tokens);
        }
    }
}
