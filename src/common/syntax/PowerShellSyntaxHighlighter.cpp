module etabli.syntax_power_shell;

import std;
import etabli.syntax;
import etabli.utils;

namespace etabli {

    namespace {

        enum StringState : std::uint32_t {
            BLOCK_COMMENT = 1,
            SINGLE_QUOTED,
            DOUBLE_QUOTED,
            SINGLE_HERE_STRING,
            DOUBLE_HERE_STRING,
        };

        bool isWordChar(const char value) {
            return value == '_' || std::isalnum(static_cast<unsigned char>(value)) != 0 ||
                   static_cast<unsigned char>(value) >= 128;
        }

        bool isDigit(const char value) { return std::isdigit(static_cast<unsigned char>(value)) != 0; }

    }

    std::uint32_t PowerShellSyntaxHighlighter::tokenize(
        const std::string &line,
        std::uint32_t state,
        std::vector<Token> &tokens) const {
        static const std::set<std::string, std::less<>> keywords{
            "begin",        "break", "catch",    "class", "clean", "continue", "data",    "define",   "do",
            "dynamicparam", "else",  "elseif",   "end",   "enum",  "exit",     "filter",  "finally",  "for",
            "foreach",      "from",  "function", "if",    "in",    "param",    "process", "return",   "switch",
            "throw",        "trap",  "try",      "until", "using", "var",      "while",   "workflow",
        };
        static const std::set<std::string, std::less<>> operators{
            "-and",     "-as",           "-band",        "-bnot",     "-bor",       "-bxor",      "-ccontains",
            "-ceq",     "-cge",          "-cgt",         "-cle",      "-clike",     "-clt",       "-cmatch",
            "-cne",     "-cnotcontains", "-cnotin",      "-cnotlike", "-cnotmatch", "-contains",  "-creplace",
            "-csplit",  "-eq",           "-f",           "-ge",       "-gt",        "-icontains", "-ieq",
            "-ige",     "-igt",          "-ile",         "-ilike",    "-ilt",       "-imatch",    "-in",
            "-ine",     "-inotcontains", "-inotin",      "-inotlike", "-inotmatch", "-ireplace",  "-is",
            "-isnot",   "-isplit",       "-join",        "-le",       "-like",      "-lt",        "-match",
            "-ne",      "-not",          "-notcontains", "-notin",    "-notlike",   "-notmatch",  "-or",
            "-replace", "-shl",          "-shr",         "-split",    "-xor",
        };
        const std::string_view text{line};
        std::size_t index = 0;
        const auto emit = [&](const std::size_t start, const TokenType type) {
            if (index > start) {
                tokens.emplace_back(start, index - start, type);
            }
        };
        if (state == SINGLE_HERE_STRING || state == DOUBLE_HERE_STRING) {
            const auto terminator = state == SINGLE_HERE_STRING ? "'@" : "\"@";
            if (!text.starts_with(terminator)) {
                index = text.size();
                emit(0, TokenType::STRING);
                return state;
            }
            index = 2;
            emit(0, TokenType::STRING);
            state = STATE_NONE;
        }

        while (index < text.size()) {
            const auto start = index;
            const auto current = text[index];
            const auto next = index + 1 < text.size() ? text[index + 1] : '\0';
            if (state == BLOCK_COMMENT || (current == '<' && next == '#')) {
                const auto end = text.find("#>", index + (state == BLOCK_COMMENT ? 0 : 2));
                index = end == text.npos ? text.size() : end + 2;
                emit(start, TokenType::COMMENT);
                state = end == text.npos ? BLOCK_COMMENT : STATE_NONE;
            } else if (state == SINGLE_QUOTED || state == DOUBLE_QUOTED || current == '\'' || current == '"') {
                if (state == STATE_NONE) {
                    state = current == '\'' ? SINGLE_QUOTED : DOUBLE_QUOTED;
                    ++index;
                }
                const auto quote = state == SINGLE_QUOTED ? '\'' : '"';
                while (index < text.size()) {
                    const auto value = text[index++];
                    if ((quote == '"' && value == '`' && index < text.size()) ||
                        (value == quote && index < text.size() && text[index] == quote)) {
                        ++index;
                    } else if (value == quote) {
                        state = STATE_NONE;
                        break;
                    }
                }
                emit(start, TokenType::STRING);
            } else if (
                current == '@' && (next == '\'' || next == '"') &&
                text.find_first_not_of(" \t\r", index + 2) == text.npos) {
                index = text.size();
                emit(start, TokenType::STRING);
                state = next == '\'' ? SINGLE_HERE_STRING : DOUBLE_HERE_STRING;
            } else if (current == '#') {
                index = text.size();
                emit(start, TokenType::COMMENT);
            } else if (current == '`' && index + 1 < text.size()) {
                index += 2;
                emit(start, TokenType::TEXT);
            } else if (
                (current == '$' && (next == '{' || next == '?' || next == '^' || next == '$')) ||
                ((current == '$' || current == '@') && isWordChar(next))) {
                ++index;
                if (next == '{') {
                    const auto end = text.find('}', index + 1);
                    index = end == text.npos ? text.size() : end + 1;
                } else if (!isWordChar(next)) {
                    ++index;
                } else {
                    while (index < text.size() &&
                           (isWordChar(text[index]) ||
                            (text[index] == ':' && index + 1 < text.size() && isWordChar(text[index + 1])))) {
                        ++index;
                    }
                }
                const auto name = to_lower(line.substr(start, index - start));
                emit(
                    start,
                    name == "$true" || name == "$false" || name == "$null" ? TokenType::CONSTANT : TokenType::BUILTIN);
            } else if (isDigit(current) || (current == '.' && isDigit(next))) {
                ++index;
                while (index < text.size() &&
                       (isWordChar(text[index]) ||
                        (text[index] == '.' && index + 1 < text.size() && isDigit(text[index + 1])) ||
                        ((text[index] == '+' || text[index] == '-') &&
                         (text[index - 1] == 'e' || text[index - 1] == 'E') && index + 1 < text.size() &&
                         isDigit(text[index + 1])))) {
                    ++index;
                }
                emit(start, TokenType::NUMBER);
            } else if (isWordChar(current) || (current == '-' && isWordChar(next))) {
                ++index;
                while (index < text.size() && (isWordChar(text[index]) || text[index] == '-')) {
                    ++index;
                }
                const auto word = to_lower(line.substr(start, index - start));
                if (keywords.contains(word)) {
                    emit(start, TokenType::KEYWORD);
                } else if (operators.contains(word)) {
                    emit(start, TokenType::OPERATOR);
                }
            } else {
                ++index;
                if (std::string_view{"+-*/%=!&|.,;:()[]{}<>?@$"}.contains(current)) {
                    emit(start, TokenType::OPERATOR);
                }
            }
        }
        return state;
    }

}
