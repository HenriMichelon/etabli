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

module etabli.edit.sources.syntax_python;

namespace etabli::edit {

    namespace {

        bool isSpace(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

        bool isHexDigit(const char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }

        bool isOctalDigit(const char c) { return (c >= '0') && (c <= '7'); }

        bool isBinaryDigit(const char c) { return (c == '0') || (c == '1'); }

        bool isWordStart(const char c) { return (c == '_') || (std::isalpha(static_cast<unsigned char>(c)) != 0); }

        bool isWordChar(const char c) { return (c == '_') || (std::isalnum(static_cast<unsigned char>(c)) != 0); }

        std::size_t skipSpaces(const std::string &line,
                               std::size_t index) {
            while ((index < line.size()) && isSpace(line[index])) {
                index++;
            }
            return index;
        }

        bool isStatementStart(const std::string &line,
                              const std::size_t start) {
            for (auto index = std::size_t{0}; index < start; index++) {
                if (!isSpace(line[index])) {
                    return false;
                }
            }
            auto end = line.size();
            while ((end > start) && isSpace(line[end - 1])) {
                end--;
            }
            return (end > start) && (line[end - 1] == ':');
        }

        std::size_t literalPrefixLength(const std::string &line,
                                        const std::size_t index) {
            static constexpr auto
                prefixes = std::array<std::string_view, 8>{"rb", "br", "rf", "fr", "r", "b", "f", "u"};
            for (const auto &prefix : prefixes) {
                const auto quote = index + prefix.size();
                if (quote >= line.size()) {
                    continue;
                }
                auto matches = true;
                for (auto offset = std::size_t{0}; offset < prefix.size(); offset++) {
                    matches = matches &&
                              (std::tolower(static_cast<unsigned char>(line[index + offset])) == prefix[offset]);
                }
                if (matches && ((line[quote] == '"') || (line[quote] == '\''))) {
                    return prefix.size();
                }
            }
            return 0;
        }

        std::size_t operatorLength(const std::string &line,
                                   const std::size_t index) {
            static constexpr auto threeBytes = std::array{"**=", "//=", "<<=", ">>=", "..."};
            static constexpr auto twoBytes = std::array{"**",
                                                        "//",
                                                        "<<",
                                                        ">>",
                                                        "<=",
                                                        ">=",
                                                        "==",
                                                        "!=",
                                                        ":=",
                                                        "->",
                                                        "+=",
                                                        "-=",
                                                        "*=",
                                                        "/=",
                                                        "%=",
                                                        "&=",
                                                        "|=",
                                                        "^=",
                                                        "@="};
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

    PythonSyntaxHighlighter::PythonSyntaxHighlighter()
        : keywords{"and",
                   "as",
                   "assert",
                   "async",
                   "await",
                   "break",
                   "class",
                   "continue",
                   "def",
                   "del",
                   "elif",
                   "else",
                   "except",
                   "finally",
                   "for",
                   "from",
                   "global",
                   "if",
                   "import",
                   "in",
                   "is",
                   "lambda",
                   "nonlocal",
                   "not",
                   "or",
                   "pass",
                   "raise",
                   "return",
                   "try",
                   "while",
                   "with",
                   "yield"},
          softKeywords{"case",
                       "match"},
          constants{"True",
                    "False",
                    "None",
                    "NotImplemented",
                    "Ellipsis",
                    "self",
                    "cls",
                    "__all__",
                    "__debug__",
                    "__doc__",
                    "__file__",
                    "__name__",
                    "__package__",
                    "__spec__",
                    "__version__"},
          types{"bool",
                "bytearray",
                "bytes",
                "complex",
                "dict",
                "float",
                "frozenset",
                "int",
                "list",
                "memoryview",
                "object",
                "range",
                "set",
                "slice",
                "str",
                "tuple",
                "type",
                "Annotated",
                "Any",
                "Callable",
                "ClassVar",
                "Dict",
                "Final",
                "Generic",
                "Iterable",
                "Iterator",
                "List",
                "Literal",
                "Mapping",
                "NamedTuple",
                "Never",
                "NoReturn",
                "Optional",
                "Protocol",
                "Self",
                "Sequence",
                "Set",
                "Tuple",
                "Type",
                "TypeVar",
                "TypedDict",
                "Union"},
          builtins{"abs",
                   "aiter",
                   "all",
                   "anext",
                   "any",
                   "ascii",
                   "bin",
                   "breakpoint",
                   "callable",
                   "chr",
                   "classmethod",
                   "compile",
                   "delattr",
                   "dir",
                   "divmod",
                   "enumerate",
                   "eval",
                   "exec",
                   "filter",
                   "format",
                   "getattr",
                   "globals",
                   "hasattr",
                   "hash",
                   "help",
                   "hex",
                   "id",
                   "input",
                   "isinstance",
                   "issubclass",
                   "iter",
                   "len",
                   "locals",
                   "map",
                   "max",
                   "min",
                   "next",
                   "oct",
                   "open",
                   "ord",
                   "pow",
                   "print",
                   "property",
                   "repr",
                   "reversed",
                   "round",
                   "setattr",
                   "sorted",
                   "staticmethod",
                   "sum",
                   "super",
                   "vars",
                   "zip",
                   "__import__",
                   "ArithmeticError",
                   "AssertionError",
                   "AttributeError",
                   "BaseException",
                   "BufferError",
                   "DeprecationWarning",
                   "EOFError",
                   "Exception",
                   "FileExistsError",
                   "FileNotFoundError",
                   "FloatingPointError",
                   "GeneratorExit",
                   "ImportError",
                   "IndentationError",
                   "IndexError",
                   "InterruptedError",
                   "IsADirectoryError",
                   "KeyError",
                   "KeyboardInterrupt",
                   "LookupError",
                   "MemoryError",
                   "ModuleNotFoundError",
                   "NameError",
                   "NotADirectoryError",
                   "NotImplementedError",
                   "OSError",
                   "OverflowError",
                   "PermissionError",
                   "RecursionError",
                   "ReferenceError",
                   "RuntimeError",
                   "RuntimeWarning",
                   "StopAsyncIteration",
                   "StopIteration",
                   "SyntaxError",
                   "SystemError",
                   "SystemExit",
                   "TabError",
                   "TimeoutError",
                   "TypeError",
                   "UnboundLocalError",
                   "UnicodeDecodeError",
                   "UnicodeEncodeError",
                   "UnicodeError",
                   "UserWarning",
                   "ValueError",
                   "Warning",
                   "ZeroDivisionError"} {}

    std::size_t PythonSyntaxHighlighter::scanNumber(const std::string &line,
                                                    const std::size_t index,
                                                    bool &malformed) {
        const auto size = line.size();
        auto position = index;
        malformed = false;
        const auto digits = [&line, size, &position](bool (*accepted)(char)) {
            const auto start = position;
            while ((position < size) && (accepted(line[position]) || (line[position] == '_'))) {
                position++;
            }
            return position > start;
        };
        const auto base = ((line[position] == '0') && ((position + 1) < size))
                              ? static_cast<char>(std::tolower(static_cast<unsigned char>(line[position + 1])))
                              : '\0';
        if ((base == 'x') || (base == 'o') || (base == 'b')) {
            position += 2;
            if (!digits(base == 'x' ? isHexDigit : (base == 'o' ? isOctalDigit : isBinaryDigit))) {
                malformed = true;
            }
        } else {
            digits(isDigit);
            if ((position < size) && (line[position] == '.')) {
                position++;
                digits(isDigit);
            }
            if ((position < size) && ((line[position] == 'e') || (line[position] == 'E'))) {
                auto exponent = position + 1;
                if ((exponent < size) && ((line[exponent] == '+') || (line[exponent] == '-'))) {
                    exponent++;
                }
                if ((exponent < size) && isDigit(line[exponent])) {
                    position = exponent;
                    digits(isDigit);
                }
            }
            if ((position < size) && ((line[position] == 'j') || (line[position] == 'J'))) {
                position++;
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

    std::size_t PythonSyntaxHighlighter::scanString(const std::string &line,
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

    std::size_t PythonSyntaxHighlighter::scanTripleString(const std::string &line,
                                                          const std::size_t index,
                                                          const char quote,
                                                          bool &unterminated) {
        const auto size = line.size();
        auto position = index;
        unterminated = true;
        while (position < size) {
            if (line[position] == '\\') {
                position += 2;
                continue;
            }
            if ((line[position] == quote) && ((position + 2) < size) && (line[position + 1] == quote) &&
                (line[position + 2] == quote)) {
                unterminated = false;
                return position + 3;
            }
            position++;
        }
        return size;
    }

    std::size_t PythonSyntaxHighlighter::scanDecorator(const std::string &line,
                                                       const std::size_t index) {
        auto position = index + 1;
        while ((position < line.size()) && (isWordChar(line[position]) || (line[position] == '.'))) {
            position++;
        }
        return position;
    }

    TokenType PythonSyntaxHighlighter::wordType(const std::string &line,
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
        if (softKeywords.contains(word) && isStatementStart(line, start)) {
            return TokenType::KEYWORD;
        }
        if (previous == "class") {
            return TokenType::TYPE;
        }
        if (previous == "def") {
            return TokenType::FUNCTION;
        }
        if (types.contains(word)) {
            return TokenType::TYPE;
        }
        if (builtins.contains(word)) {
            return TokenType::BUILTIN;
        }
        const auto next = skipSpaces(line, end);
        if ((next < line.size()) && (line[next] == '(')) {
            return TokenType::FUNCTION;
        }
        return TokenType::TEXT;
    }

    std::uint32_t PythonSyntaxHighlighter::tokenize(const std::string &line,
                                                    const std::uint32_t state,
                                                    std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};

        switch (stateKind(state)) {
        case TRIPLE_STRING: {
            auto unterminated = false;
            const auto end = scanTripleString(line, 0, stateQuote(state), unterminated);
            if (size > 0) {
                tokens.push_back({0, end, TokenType::STRING});
            }
            if (unterminated) {
                return state;
            }
            index = end;
            break;
        }
        case STRING: {
            auto unterminated = false;
            auto continued = false;
            const auto end = scanString(line, 0, stateQuote(state), unterminated, continued);
            tokens.push_back({0, end, unterminated ? TokenType::ERROR : TokenType::STRING});
            if (continued) {
                return state;
            }
            index = end;
            break;
        }
        default:
            break;
        }

        if ((index == 0) && line.starts_with("#!")) {
            tokens.push_back({0, size, TokenType::PREPROCESSOR});
            return STATE_NONE;
        }

        auto atLineStart = index == 0;
        auto previous = std::string{};
        while (index < size) {
            const auto c = line[index];
            if (isSpace(c)) {
                index++;
                continue;
            }

            if (c == '#') {
                tokens.push_back({index, size - index, TokenType::COMMENT});
                return STATE_NONE;
            }

            if (atLineStart && (c == '@') && ((index + 1) < size) && isWordStart(line[index + 1])) {
                const auto end = scanDecorator(line, index);
                tokens.push_back({index, end - index, TokenType::PREPROCESSOR});
                atLineStart = false;
                index = end;
                continue;
            }
            atLineStart = false;

            if ((c == '"') || (c == '\'') || isWordStart(c)) {
                const auto prefix = (c == '"') || (c == '\'') ? std::size_t{0} : literalPrefixLength(line, index);
                if ((prefix > 0) || (c == '"') || (c == '\'')) {
                    const auto quoteIndex = index + prefix;
                    const auto quote = line[quoteIndex];
                    if (((quoteIndex + 2) < size) && (line[quoteIndex + 1] == quote) &&
                        (line[quoteIndex + 2] == quote)) {
                        auto unterminated = false;
                        const auto end = scanTripleString(line, quoteIndex + 3, quote, unterminated);
                        tokens.push_back({index, end - index, TokenType::STRING});
                        if (unterminated) {
                            return makeState(TRIPLE_STRING, quote);
                        }
                        index = end;
                        continue;
                    }
                    auto unterminated = false;
                    auto continued = false;
                    const auto end = scanString(line, quoteIndex + 1, quote, unterminated, continued);
                    tokens.push_back({index, end - index, unterminated ? TokenType::ERROR : TokenType::STRING});
                    if (continued) {
                        return makeState(STRING, quote);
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
            if (c != '.') {
                previous.clear();
            }
            index += length;
        }
        return STATE_NONE;
    }

}
