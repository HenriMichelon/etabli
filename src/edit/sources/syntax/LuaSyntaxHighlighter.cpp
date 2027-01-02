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

module etabli.edit.sources.syntax_lua;

namespace etabli::edit {

    namespace {

        bool isSpace(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

        bool isHexDigit(const char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }

        bool isWordStart(const char c) { return (c == '_') || (std::isalpha(static_cast<unsigned char>(c)) != 0); }

        bool isWordChar(const char c) { return (c == '_') || (std::isalnum(static_cast<unsigned char>(c)) != 0); }

        std::size_t operatorLength(const std::string &line,
                                   const std::size_t index) {
            static constexpr auto twoBytes = std::array{"==", "~=", "<=", ">=", "//", "..", "::", "<<", ">>"};
            if (line.compare(index, 3, "...") == 0) {
                return 3;
            }
            for (const auto *op : twoBytes) {
                if (line.compare(index, 2, op) == 0) {
                    return 2;
                }
            }
            return 1;
        }

    }

    LuaSyntaxHighlighter::LuaSyntaxHighlighter()
        : keywords{"and",
                   "break",
                   "do",
                   "else",
                   "elseif",
                   "end",
                   "for",
                   "function",
                   "goto",
                   "if",
                   "in",
                   "local",
                   "not",
                   "or",
                   "repeat",
                   "return",
                   "then",
                   "until",
                   "while"},
          constants{"nil",
                    "true",
                    "false",
                    "_G",
                    "_ENV",
                    "_VERSION",
                    "self"},
          builtins{"assert",
                   "collectgarbage",
                   "dofile",
                   "error",
                   "getmetatable",
                   "ipairs",
                   "load",
                   "loadfile",
                   "loadstring",
                   "next",
                   "pairs",
                   "pcall",
                   "print",
                   "rawequal",
                   "rawget",
                   "rawlen",
                   "rawset",
                   "require",
                   "select",
                   "setmetatable",
                   "tonumber",
                   "tostring",
                   "type",
                   "unpack",
                   "xpcall",
                   "coroutine",
                   "debug",
                   "io",
                   "math",
                   "os",
                   "package",
                   "string",
                   "table",
                   "utf8"} {}

    void LuaSyntaxHighlighter::addBuiltins(const std::vector<std::string> &names) {
        builtins.insert(names.begin(), names.end());
    }

    int LuaSyntaxHighlighter::longBracketAt(const std::string &line,
                                            const std::size_t index) {
        if ((index >= line.size()) || (line[index] != '[')) {
            return -1;
        }
        auto end = index + 1;
        while ((end < line.size()) && (line[end] == '=')) {
            end++;
        }
        if ((end >= line.size()) || (line[end] != '[')) {
            return -1;
        }
        return static_cast<int>(end - index - 1);
    }

    std::size_t LuaSyntaxHighlighter::scanLongBracket(const std::string &line,
                                                      const std::size_t index,
                                                      const std::size_t level) {
        const auto closing = "]" + std::string(level, '=') + "]";
        const auto found = line.find(closing, index);
        return found == std::string::npos ? std::string::npos : found + closing.size();
    }

    std::size_t LuaSyntaxHighlighter::scanNumber(const std::string &line,
                                                 const std::size_t index,
                                                 bool &malformed) {
        const auto size = line.size();
        auto position = index;
        const auto *exponent = "eE";
        malformed = false;
        if ((line[position] == '0') && ((position + 1) < size) &&
            ((line[position + 1] == 'x') || (line[position + 1] == 'X'))) {
            position += 2;
            exponent = "pP";
            while ((position < size) && (isHexDigit(line[position]) || (line[position] == '.'))) {
                position++;
            }
        } else {
            while ((position < size) && (isDigit(line[position]) || (line[position] == '.'))) {
                position++;
            }
        }
        if ((position < size) && ((line[position] == exponent[0]) || (line[position] == exponent[1]))) {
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
        if ((position < size) && isWordChar(line[position])) {
            malformed = true;
            while ((position < size) && isWordChar(line[position])) {
                position++;
            }
        }
        return position;
    }

    std::size_t LuaSyntaxHighlighter::scanShortString(const std::string &line,
                                                      const std::size_t index,
                                                      bool &unterminated) {
        const auto size = line.size();
        const auto quote = line[index];
        auto position = index + 1;
        unterminated = true;
        while (position < size) {
            if (line[position] == '\\') {
                position = std::min(position + 2, size);
                continue;
            }
            if (line[position] == quote) {
                position++;
                unterminated = false;
                break;
            }
            position++;
        }
        return position;
    }

    TokenType LuaSyntaxHighlighter::wordType(const std::string &line,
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
        if (previous == "function") {
            return TokenType::FUNCTION;
        }
        auto next = end;
        while ((next < line.size()) && isSpace(line[next])) {
            next++;
        }
        if ((next < line.size()) &&
            ((line[next] == '(') || (line[next] == '{') || (line[next] == '"') || (line[next] == '\''))) {
            return TokenType::FUNCTION;
        }
        return TokenType::TEXT;
    }

    std::uint32_t LuaSyntaxHighlighter::tokenize(const std::string &line,
                                                 const std::uint32_t state,
                                                 std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};

        if (state != STATE_NONE) {
            const auto type = stateKind(state) == LONG_COMMENT ? TokenType::COMMENT : TokenType::STRING;
            const auto end = scanLongBracket(line, 0, stateLevel(state));
            if (end == std::string::npos) {
                if (size > 0) {
                    tokens.push_back({0, size, type});
                }
                return state;
            }
            tokens.push_back({0, end, type});
            index = end;
        }

        if ((index == 0) && line.starts_with("#!")) {
            tokens.push_back({0, size, TokenType::PREPROCESSOR});
            return STATE_NONE;
        }

        auto previous = std::string{};
        while (index < size) {
            const auto c = line[index];
            if (isSpace(c)) {
                index++;
                continue;
            }

            if ((c == '-') && ((index + 1) < size) && (line[index + 1] == '-')) {
                const auto level = longBracketAt(line, index + 2);
                if (level >= 0) {
                    const auto content = index + 2 + static_cast<std::size_t>(level) + 2;
                    const auto end = scanLongBracket(line, content, static_cast<std::size_t>(level));
                    if (end == std::string::npos) {
                        tokens.push_back({index, size - index, TokenType::COMMENT});
                        return makeState(LONG_COMMENT, static_cast<std::size_t>(level));
                    }
                    tokens.push_back({index, end - index, TokenType::COMMENT});
                    index = end;
                    continue;
                }
                tokens.push_back({index, size - index, TokenType::COMMENT});
                return STATE_NONE;
            }

            if (c == '[') {
                const auto level = longBracketAt(line, index);
                if (level >= 0) {
                    const auto content = index + static_cast<std::size_t>(level) + 2;
                    const auto end = scanLongBracket(line, content, static_cast<std::size_t>(level));
                    if (end == std::string::npos) {
                        tokens.push_back({index, size - index, TokenType::STRING});
                        return makeState(LONG_STRING, static_cast<std::size_t>(level));
                    }
                    tokens.push_back({index, end - index, TokenType::STRING});
                    index = end;
                    continue;
                }
            }

            if ((c == '"') || (c == '\'')) {
                auto unterminated = false;
                const auto end = scanShortString(line, index, unterminated);
                tokens.push_back({index, end - index, unterminated ? TokenType::ERROR : TokenType::STRING});
                index = end;
                continue;
            }

            if (isDigit(c) || ((c == '.') && ((index + 1) < size) && isDigit(line[index + 1]))) {
                auto malformed = false;
                const auto end = scanNumber(line, index, malformed);
                tokens.push_back({index, end - index, malformed ? TokenType::ERROR : TokenType::NUMBER});
                index = end;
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
                previous = line.substr(index, end - index);
                index = end;
                continue;
            }

            const auto length = operatorLength(line, index);
            tokens.push_back({index, length, TokenType::OPERATOR});
            if ((c != '.') && (c != ':')) {
                previous.clear();
            }
            index += length;
        }
        return STATE_NONE;
    }

}
