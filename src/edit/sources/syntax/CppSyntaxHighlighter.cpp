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

module etabli.edit.sources.syntax_cpp;

namespace etabli::edit {

    namespace {

        bool isSpace(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

        bool isHexDigit(const char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }

        bool isWordStart(const char c) { return (c == '_') || (std::isalpha(static_cast<unsigned char>(c)) != 0); }

        bool isWordChar(const char c) { return (c == '_') || (std::isalnum(static_cast<unsigned char>(c)) != 0); }

        bool isSpliced(const std::string &line) { return line.ends_with('\\'); }

        std::size_t skipSpaces(const std::string &line,
                               std::size_t index) {
            while ((index < line.size()) && isSpace(line[index])) {
                index++;
            }
            return index;
        }

        std::size_t literalPrefixLength(const std::string &line,
                                        const std::size_t index,
                                        bool &raw) {
            static constexpr auto
                prefixes = std::array<std::string_view, 9>{"u8R", "u8", "uR", "UR", "LR", "R", "u", "U", "L"};
            for (const auto &prefix : prefixes) {
                if (line.compare(index, prefix.size(), prefix) != 0) {
                    continue;
                }
                const auto quote = index + prefix.size();
                if (quote >= line.size()) {
                    continue;
                }
                const auto isRaw = prefix.back() == 'R';
                if ((line[quote] == '"') || ((line[quote] == '\'') && !isRaw)) {
                    raw = isRaw;
                    return prefix.size();
                }
            }
            return 0;
        }

        std::size_t operatorLength(const std::string &line,
                                   const std::size_t index) {
            static constexpr auto threeBytes = std::array{"<=>", "<<=", ">>=", "...", "->*"};
            static constexpr auto twoBytes = std::array{
                "::", "->", "++", "--", "<<", ">>", "<=", ">=", "==", "!=", "&&",
                "||", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", ".*"};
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

    CppSyntaxHighlighter::CppSyntaxHighlighter()
        : keywords{"alignas",
                   "alignof",
                   "and",
                   "and_eq",
                   "asm",
                   "auto",
                   "bitand",
                   "bitor",
                   "break",
                   "case",
                   "catch",
                   "class",
                   "co_await",
                   "co_return",
                   "co_yield",
                   "compl",
                   "concept",
                   "const",
                   "const_cast",
                   "consteval",
                   "constexpr",
                   "constinit",
                   "continue",
                   "decltype",
                   "default",
                   "delete",
                   "do",
                   "dynamic_cast",
                   "else",
                   "enum",
                   "explicit",
                   "export",
                   "extern",
                   "final",
                   "for",
                   "friend",
                   "goto",
                   "if",
                   "import",
                   "inline",
                   "module",
                   "mutable",
                   "namespace",
                   "new",
                   "noexcept",
                   "not",
                   "not_eq",
                   "operator",
                   "or",
                   "or_eq",
                   "override",
                   "private",
                   "protected",
                   "public",
                   "register",
                   "reinterpret_cast",
                   "requires",
                   "return",
                   "sizeof",
                   "static",
                   "static_assert",
                   "static_cast",
                   "struct",
                   "switch",
                   "template",
                   "thread_local",
                   "throw",
                   "try",
                   "typedef",
                   "typeid",
                   "typename",
                   "union",
                   "using",
                   "virtual",
                   "volatile",
                   "while",
                   "xor",
                   "xor_eq"},
          constants{"true",
                    "false",
                    "nullptr",
                    "this",
                    "NULL",
                    "__FILE__",
                    "__LINE__",
                    "__func__",
                    "__DATE__",
                    "__TIME__",
                    "__VA_ARGS__"},
          directives{"define",
                     "elif",
                     "elifdef",
                     "elifndef",
                     "else",
                     "endif",
                     "error",
                     "if",
                     "ifdef",
                     "ifndef",
                     "include",
                     "include_next",
                     "line",
                     "pragma",
                     "undef",
                     "warning",
                     "import",
                     "export",
                     "module"},
          types{"bool",
                "char",
                "char8_t",
                "char16_t",
                "char32_t",
                "double",
                "float",
                "int",
                "long",
                "short",
                "signed",
                "unsigned",
                "void",
                "wchar_t",
                "int8_t",
                "int16_t",
                "int32_t",
                "int64_t",
                "uint8_t",
                "uint16_t",
                "uint32_t",
                "uint64_t",
                "intptr_t",
                "uintptr_t",
                "intmax_t",
                "uintmax_t",
                "size_t",
                "ssize_t",
                "ptrdiff_t",
                "nullptr_t",
                "byte"},
          builtins{"std",
                   "array",
                   "deque",
                   "forward_list",
                   "list",
                   "map",
                   "multimap",
                   "multiset",
                   "set",
                   "span",
                   "string",
                   "string_view",
                   "unordered_map",
                   "unordered_set",
                   "vector",
                   "pair",
                   "tuple",
                   "optional",
                   "variant",
                   "any",
                   "expected",
                   "function",
                   "bitset",
                   "shared_ptr",
                   "unique_ptr",
                   "weak_ptr",
                   "make_shared",
                   "make_unique",
                   "initializer_list",
                   "exception",
                   "runtime_error",
                   "logic_error",
                   "move",
                   "forward",
                   "swap",
                   "begin",
                   "end",
                   "format",
                   "print",
                   "println",
                   "cin",
                   "cout",
                   "cerr",
                   "clog",
                   "endl"} {}

    void CppSyntaxHighlighter::addTypes(const std::vector<std::string> &names) {
        types.insert(names.begin(), names.end());
    }

    void CppSyntaxHighlighter::addBuiltins(const std::vector<std::string> &names) {
        builtins.insert(names.begin(), names.end());
    }

    std::size_t CppSyntaxHighlighter::scanNumber(const std::string &line,
                                                 const std::size_t index,
                                                 bool &malformed) {
        const auto size = line.size();
        auto position = index;
        const auto *exponent = "eE";
        auto binary = false;
        malformed = false;
        const auto separator = [&line, size](const std::size_t at) {
            return (line[at] == '\'') && ((at + 1) < size) && isHexDigit(line[at + 1]);
        };
        if ((line[position] == '0') && ((position + 1) < size) &&
            ((line[position + 1] == 'x') || (line[position + 1] == 'X'))) {
            position += 2;
            exponent = "pP";
            while ((position < size) &&
                   (isHexDigit(line[position]) || (line[position] == '.') || separator(position))) {
                position++;
            }
        } else if ((line[position] == '0') && ((position + 1) < size) &&
                   ((line[position + 1] == 'b') || (line[position + 1] == 'B'))) {
            position += 2;
            binary = true;
            while ((position < size) && ((line[position] == '0') || (line[position] == '1') || separator(position))) {
                position++;
            }
        } else {
            while ((position < size) && (isDigit(line[position]) || (line[position] == '.') || separator(position))) {
                position++;
            }
        }
        if (!binary && (position < size) && ((line[position] == exponent[0]) || (line[position] == exponent[1]))) {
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
        while ((position < size) && isWordChar(line[position])) {
            position++;
        }
        return position;
    }

    std::size_t CppSyntaxHighlighter::scanRawString(const std::string &line,
                                                    const std::size_t index,
                                                    std::size_t &delimiterLength,
                                                    bool &unterminated) {
        const auto size = line.size();
        auto position = index + 1;
        const auto start = position;
        while ((position < size) && (line[position] != '(') && ((position - start) < MAX_RAW_DELIMITER)) {
            position++;
        }
        unterminated = false;
        if ((position >= size) || (line[position] != '(')) {
            delimiterLength = 0;
            return std::string::npos;
        }
        const auto delimiter = line.substr(start, position - start);
        delimiterLength = delimiter.size();
        const auto closing = ")" + delimiter + "\"";
        const auto found = line.find(closing, position + 1);
        if (found == std::string::npos) {
            unterminated = true;
            return size;
        }
        return found + closing.size();
    }

    std::size_t CppSyntaxHighlighter::scanRawStringEnd(const std::string &line,
                                                       const std::size_t index,
                                                       const std::size_t delimiterLength) {
        auto position = index;
        while (position < line.size()) {
            const auto closing = line.find(')', position);
            if (closing == std::string::npos) {
                return std::string::npos;
            }
            const auto quote = closing + delimiterLength + 1;
            if ((quote < line.size()) && (line[quote] == '"')) {
                return quote + 1;
            }
            position = closing + 1;
        }
        return std::string::npos;
    }

    std::size_t CppSyntaxHighlighter::scanPreprocessor(const std::string &line,
                                                       const std::size_t index,
                                                       std::vector<Token> &tokens) const {
        auto position = skipSpaces(line, index + 1);
        auto end = position;
        while ((end < line.size()) && isWordChar(line[end])) {
            end++;
        }
        const auto directive = std::string_view{line}.substr(position, end - position);
        tokens.push_back({index, std::max(end - index, std::size_t{1}), TokenType::PREPROCESSOR});
        if (!directives.contains(directive)) {
            return end;
        }
        if ((directive != "include") && (directive != "include_next") && (directive != "import")) {
            return end;
        }
        position = skipSpaces(line, end);
        if ((position >= line.size()) || (line[position] != '<')) {
            return end;
        }
        const auto closing = line.find('>', position);
        const auto header = closing == std::string::npos ? line.size() : closing + 1;
        tokens.push_back({position, header - position, TokenType::STRING});
        return header;
    }

    TokenType CppSyntaxHighlighter::wordType(const std::string &line,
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
        if (types.contains(word)) {
            return TokenType::TYPE;
        }
        if (builtins.contains(word)) {
            return TokenType::BUILTIN;
        }
        if ((previous == "class") || (previous == "struct") || (previous == "union") || (previous == "enum") ||
            (previous == "namespace") || (previous == "typename") || (previous == "concept") || (previous == "using") ||
            (previous == "public") || (previous == "protected") || (previous == "private")) {
            return TokenType::TYPE;
        }
        if (line.compare(end, 2, "::") == 0) {
            return TokenType::TYPE;
        }
        if ((start > 0) && (line[start - 1] == '~')) {
            return TokenType::FUNCTION;
        }
        const auto next = skipSpaces(line, end);
        if ((next < line.size()) && (line[next] == '(')) {
            return TokenType::FUNCTION;
        }
        return TokenType::TEXT;
    }

    std::uint32_t CppSyntaxHighlighter::tokenize(const std::string &line,
                                                 const std::uint32_t state,
                                                 std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};
        auto preprocessor = false;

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
        case LINE_COMMENT: {
            if (size > 0) {
                tokens.push_back({0, size, TokenType::COMMENT});
            }
            return isSpliced(line) ? state : STATE_NONE;
        }
        case RAW_STRING: {
            const auto end = scanRawStringEnd(line, 0, stateData(state));
            if (end == std::string::npos) {
                if (size > 0) {
                    tokens.push_back({0, size, TokenType::STRING});
                }
                return state;
            }
            tokens.push_back({0, end, TokenType::STRING});
            index = end;
            break;
        }
        case STRING:
        case CHARACTER: {
            const auto quote = stateKind(state) == STRING ? '"' : '\'';
            auto unterminated = false;
            auto continued = false;
            const auto end = scanString(line, 0, quote, unterminated, continued);
            tokens.push_back({0, end, unterminated ? TokenType::ERROR : TokenType::STRING});
            if (continued) {
                return state;
            }
            index = end;
            break;
        }
        case PREPROCESSOR:
            preprocessor = true;
            break;
        default:
            break;
        }

        auto atLineStart = index == 0;
        auto previous = std::string{};
        while (index < size) {
            const auto c = line[index];
            if (isSpace(c)) {
                index++;
                continue;
            }

            if ((c == '/') && ((index + 1) < size) && (line[index + 1] == '/')) {
                tokens.push_back({index, size - index, TokenType::COMMENT});
                return isSpliced(line) ? makeState(LINE_COMMENT) : STATE_NONE;
            }

            if ((c == '/') && ((index + 1) < size) && (line[index + 1] == '*')) {
                const auto found = line.find("*/", index + 2);
                if (found == std::string::npos) {
                    tokens.push_back({index, size - index, TokenType::COMMENT});
                    return makeState(BLOCK_COMMENT);
                }
                tokens.push_back({index, found + 2 - index, TokenType::COMMENT});
                index = found + 2;
                continue;
            }

            if ((c == '#') && atLineStart && !preprocessor) {
                index = scanPreprocessor(line, index, tokens);
                preprocessor = true;
                atLineStart = false;
                continue;
            }
            atLineStart = false;

            if ((c == '"') || (c == '\'') || isWordStart(c)) {
                auto raw = false;
                const auto prefix = (c == '"') || (c == '\'') ? std::size_t{0} : literalPrefixLength(line, index, raw);
                if ((prefix > 0) || (c == '"') || (c == '\'')) {
                    const auto quoteIndex = index + prefix;
                    if (raw) {
                        auto delimiterLength = std::size_t{0};
                        auto unterminated = false;
                        const auto end = scanRawString(line, quoteIndex, delimiterLength, unterminated);
                        if (end == std::string::npos) {
                            tokens.push_back({index, size - index, TokenType::ERROR});
                            return STATE_NONE;
                        }
                        tokens.push_back({index, end - index, TokenType::STRING});
                        if (unterminated) {
                            return makeState(RAW_STRING, delimiterLength);
                        }
                        index = end;
                        continue;
                    }
                    const auto quote = line[quoteIndex];
                    auto unterminated = false;
                    auto continued = false;
                    const auto end = scanString(line, quoteIndex + 1, quote, unterminated, continued);
                    tokens.push_back({index, end - index, unterminated ? TokenType::ERROR : TokenType::STRING});
                    if (continued) {
                        return makeState(quote == '"' ? STRING : CHARACTER);
                    }
                    index = end;
                    continue;
                }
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
            if (line.compare(index, length, "::") != 0) {
                previous.clear();
            }
            index += length;
        }
        return preprocessor && isSpliced(line) ? makeState(PREPROCESSOR) : STATE_NONE;
    }

}
