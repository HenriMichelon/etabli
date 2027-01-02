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

module etabli.edit.sources.syntax_js;

namespace etabli::edit {

    namespace {

        bool isSpace(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

        bool isHexDigit(const char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }

        bool isOctalDigit(const char c) { return (c >= '0') && (c <= '7'); }

        bool isWordStart(const char c) {
            return (c == '_') || (c == '$') || (std::isalpha(static_cast<unsigned char>(c)) != 0);
        }

        bool isWordChar(const char c) {
            return (c == '_') || (c == '$') || (std::isalnum(static_cast<unsigned char>(c)) != 0);
        }

        std::size_t operatorLength(const std::string &line,
                                   const std::size_t index) {
            static constexpr auto fourBytes = std::array{">>>="};
            static constexpr auto
                threeBytes = std::array{"===", "!==", "**=", "<<=", ">>=", ">>>", "...", "&&=", "||=", "?\?="};
            static constexpr auto twoBytes = std::array{
                "=>", "==", "!=", "<=", ">=", "&&", "||", "??", "?.", "++", "--",
                "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "**", "<<", ">>"};
            for (const auto *op : fourBytes) {
                if (line.compare(index, 4, op) == 0) {
                    return 4;
                }
            }
            for (const auto *op : threeBytes) {
                if (line.compare(index, 3, op) == 0) {
                    return 3;
                }
            }
            for (const auto *op : twoBytes) {
                if (line.compare(index, 2, op) == 0) {
                    return 2;
                }
            }
            return 1;
        }

    }

    JsSyntaxHighlighter::JsSyntaxHighlighter()
        : keywords{"async",
                   "await",
                   "break",
                   "case",
                   "catch",
                   "class",
                   "const",
                   "continue",
                   "debugger",
                   "default",
                   "delete",
                   "do",
                   "else",
                   "enum",
                   "export",
                   "extends",
                   "finally",
                   "for",
                   "from",
                   "function",
                   "get",
                   "if",
                   "implements",
                   "import",
                   "in",
                   "instanceof",
                   "interface",
                   "let",
                   "new",
                   "of",
                   "package",
                   "private",
                   "protected",
                   "public",
                   "return",
                   "set",
                   "static",
                   "switch",
                   "throw",
                   "try",
                   "typeof",
                   "var",
                   "void",
                   "while",
                   "with",
                   "yield",
                   "as"},
          constants{"true",
                    "false",
                    "null",
                    "undefined",
                    "NaN",
                    "Infinity",
                    "this",
                    "super",
                    "arguments",
                    "globalThis"},
          builtins{"Object",
                   "Array",
                   "String",
                   "Number",
                   "Boolean",
                   "Function",
                   "Symbol",
                   "BigInt",
                   "Math",
                   "JSON",
                   "Date",
                   "RegExp",
                   "Map",
                   "Set",
                   "WeakMap",
                   "WeakSet",
                   "Promise",
                   "Proxy",
                   "Reflect",
                   "Error",
                   "TypeError",
                   "RangeError",
                   "SyntaxError",
                   "ReferenceError",
                   "EvalError",
                   "URIError",
                   "console",
                   "window",
                   "document",
                   "module",
                   "exports",
                   "require",
                   "process",
                   "setTimeout",
                   "setInterval",
                   "clearTimeout",
                   "clearInterval",
                   "fetch",
                   "parseInt",
                   "parseFloat",
                   "isNaN",
                   "isFinite",
                   "encodeURIComponent",
                   "decodeURIComponent",
                   "encodeURI",
                   "decodeURI"} {}

    void JsSyntaxHighlighter::addBuiltins(const std::vector<std::string> &names) {
        builtins.insert(names.begin(), names.end());
    }

    std::size_t JsSyntaxHighlighter::scanNumber(const std::string &line,
                                                const std::size_t index,
                                                bool &malformed) {
        const auto size = line.size();
        auto position = index;
        malformed = false;
        auto allowBigInt = true;
        const auto separator = [&line, size](const std::size_t at) {
            return (line[at] == '_') && ((at + 1) < size) && isHexDigit(line[at + 1]);
        };
        if ((line[position] == '0') && ((position + 1) < size) &&
            ((line[position + 1] == 'x') || (line[position + 1] == 'X'))) {
            position += 2;
            while ((position < size) && (isHexDigit(line[position]) || separator(position))) {
                position++;
            }
        } else if ((line[position] == '0') && ((position + 1) < size) &&
                   ((line[position + 1] == 'o') || (line[position + 1] == 'O'))) {
            position += 2;
            while ((position < size) && (isOctalDigit(line[position]) || separator(position))) {
                position++;
            }
        } else if ((line[position] == '0') && ((position + 1) < size) &&
                   ((line[position + 1] == 'b') || (line[position + 1] == 'B'))) {
            position += 2;
            while ((position < size) && ((line[position] == '0') || (line[position] == '1') || separator(position))) {
                position++;
            }
        } else {
            auto hasFraction = false;
            while ((position < size) && (isDigit(line[position]) || (line[position] == '.') || separator(position))) {
                if (line[position] == '.') {
                    hasFraction = true;
                }
                position++;
            }
            if ((position < size) && ((line[position] == 'e') || (line[position] == 'E'))) {
                hasFraction = true;
                position++;
                if ((position < size) && ((line[position] == '+') || (line[position] == '-'))) {
                    position++;
                }
                const auto digits = position;
                while ((position < size) && isDigit(line[position])) {
                    position++;
                }
                if (position == digits) {
                    malformed = true;
                }
            }
            allowBigInt = !hasFraction;
        }
        if (allowBigInt && (position < size) && (line[position] == 'n') &&
            (((position + 1) >= size) || !isWordChar(line[position + 1]))) {
            position++;
        }
        if ((position < size) && isWordChar(line[position])) {
            malformed = true;
            while ((position < size) && isWordChar(line[position])) {
                position++;
            }
        }
        return position;
    }

    std::size_t JsSyntaxHighlighter::scanString(const std::string &line,
                                                const std::size_t index,
                                                const char quote,
                                                bool &unterminated,
                                                bool &continued) {
        const auto size = line.size();
        auto position = index;
        unterminated = false;
        continued = false;
        while (position < size) {
            if (line[position] == '\\') {
                if ((position + 1) >= size) {
                    continued = true;
                    return size;
                }
                position += 2;
                continue;
            }
            if (line[position] == quote) {
                return position + 1;
            }
            position++;
        }
        unterminated = true;
        return size;
    }

    std::size_t JsSyntaxHighlighter::scanTemplate(const std::string &line,
                                                  const std::size_t index,
                                                  bool &unterminated) {
        const auto size = line.size();
        auto position = index;
        unterminated = true;
        while (position < size) {
            if (line[position] == '\\') {
                position = std::min(position + 2, size);
                continue;
            }
            if (line[position] == '`') {
                position++;
                unterminated = false;
                break;
            }
            position++;
        }
        return position;
    }

    std::size_t JsSyntaxHighlighter::scanRegex(const std::string &line,
                                               const std::size_t index,
                                               bool &unterminated) {
        const auto size = line.size();
        auto position = index + 1;
        auto inClass = false;
        unterminated = true;
        while (position < size) {
            const auto c = line[position];
            if (c == '\\') {
                position = std::min(position + 2, size);
                continue;
            }
            if (c == '[') {
                inClass = true;
                position++;
                continue;
            }
            if (c == ']') {
                inClass = false;
                position++;
                continue;
            }
            if ((c == '/') && !inClass) {
                position++;
                unterminated = false;
                break;
            }
            position++;
        }
        if (unterminated) {
            return index;
        }
        while ((position < size) && isWordChar(line[position])) {
            position++;
        }
        return position;
    }

    TokenType JsSyntaxHighlighter::wordType(const std::string &line,
                                            const std::size_t start,
                                            const std::size_t end,
                                            const std::string &previous) const {
        const auto word = std::string_view{line}.substr(start, end - start);
        if (constants.contains(word)) {
            return TokenType::CONSTANT;
        }
        if (keywords.contains(word)) {
            return TokenType::KEYWORD;
        }
        if (builtins.contains(word)) {
            return TokenType::BUILTIN;
        }
        if ((previous == "class") || (previous == "extends") || (previous == "instanceof") || (previous == "new")) {
            return TokenType::TYPE;
        }
        const auto next = [&line, end] {
            auto position = end;
            while ((position < line.size()) && isSpace(line[position])) {
                position++;
            }
            return position;
        }();
        if ((next < line.size()) && (line[next] == '(')) {
            return TokenType::FUNCTION;
        }
        return TokenType::TEXT;
    }

    std::uint32_t JsSyntaxHighlighter::tokenize(const std::string &line,
                                                const std::uint32_t state,
                                                std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};
        auto expectOperand = true;

        switch (stateKind(state)) {
        case BLOCK_COMMENT: {
            const auto found = line.find("*/");
            if (found == std::string::npos) {
                if (size > 0) {
                    tokens.push_back({0, size, TokenType::COMMENT});
                }
                return state;
            }
            tokens.push_back({0, found + 2, TokenType::COMMENT});
            index = found + 2;
            break;
        }
        case STRING_DOUBLE:
        case STRING_SINGLE: {
            const auto quote = stateKind(state) == STRING_DOUBLE ? '"' : '\'';
            auto unterminated = false;
            auto continued = false;
            const auto end = scanString(line, 0, quote, unterminated, continued);
            tokens.push_back({0, end, unterminated ? TokenType::ERROR : TokenType::STRING});
            if (continued) {
                return state;
            }
            index = end;
            expectOperand = false;
            break;
        }
        case TEMPLATE: {
            auto unterminated = false;
            const auto end = scanTemplate(line, 0, unterminated);
            tokens.push_back({0, end, TokenType::STRING});
            if (unterminated) {
                return state;
            }
            index = end;
            expectOperand = false;
            break;
        }
        default:
            break;
        }

        auto previous = std::string{};
        while (index < size) {
            const auto c = line[index];
            if (isSpace(c)) {
                index++;
                continue;
            }

            if ((c == '/') && ((index + 1) < size) && (line[index + 1] == '/')) {
                tokens.push_back({index, size - index, TokenType::COMMENT});
                return makeState(NONE);
            }

            if ((c == '/') && ((index + 1) < size) && (line[index + 1] == '*')) {
                const auto found = line.find("*/", index + 2);
                if (found == std::string::npos) {
                    tokens.push_back({index, size - index, TokenType::COMMENT});
                    return makeState(BLOCK_COMMENT);
                }
                tokens.push_back({index, found + 2 - index, TokenType::COMMENT});
                index = found + 2;
                expectOperand = true;
                continue;
            }

            if (c == '`') {
                auto unterminated = false;
                const auto end = scanTemplate(line, index + 1, unterminated);
                tokens.push_back({index, end - index, TokenType::STRING});
                if (unterminated) {
                    return makeState(TEMPLATE);
                }
                index = end;
                expectOperand = false;
                previous.clear();
                continue;
            }

            if ((c == '"') || (c == '\'')) {
                auto unterminated = false;
                auto continued = false;
                const auto end = scanString(line, index + 1, c, unterminated, continued);
                tokens.push_back({index, end - index, unterminated ? TokenType::ERROR : TokenType::STRING});
                if (continued) {
                    return makeState(c == '"' ? STRING_DOUBLE : STRING_SINGLE);
                }
                index = end;
                expectOperand = false;
                previous.clear();
                continue;
            }

            if (isDigit(c) || ((c == '.') && ((index + 1) < size) && isDigit(line[index + 1]))) {
                auto malformed = false;
                const auto end = scanNumber(line, index, malformed);
                tokens.push_back({index, end - index, malformed ? TokenType::ERROR : TokenType::NUMBER});
                index = end;
                expectOperand = false;
                previous.clear();
                continue;
            }

            if (isWordStart(c)) {
                auto end = index;
                while ((end < size) && isWordChar(line[end])) {
                    end++;
                }
                const auto type = wordType(line, index, end, previous);
                if (type != TokenType::TEXT) {
                    tokens.push_back({index, end - index, type});
                }
                const auto word = line.substr(index, end - index);
                expectOperand = !constants.contains(word) && keywords.contains(word);
                previous = word;
                index = end;
                continue;
            }

            if ((c == '/') && expectOperand) {
                auto unterminated = false;
                const auto end = scanRegex(line, index, unterminated);
                if (!unterminated) {
                    tokens.push_back({index, end - index, TokenType::STRING});
                    index = end;
                    expectOperand = false;
                    previous.clear();
                    continue;
                }
            }

            const auto length = operatorLength(line, index);
            tokens.push_back({index, length, TokenType::OPERATOR});
            expectOperand = (c != ')') && (c != ']');
            previous.clear();
            index += length;
        }
        return makeState(NONE);
    }

}
