module etabli.syntax_shell;

import std;
import etabli.syntax;

namespace etabli {
    namespace {
        constexpr std::string_view operators{"|&;()<> "};

        bool isNameStart(const char c) { return c == '_' || std::isalpha(static_cast<unsigned char>(c)) != 0; }

        bool isNameChar(const char c) { return isNameStart(c) || std::isdigit(static_cast<unsigned char>(c)) != 0; }

        std::size_t variableEnd(
            const std::string_view line,
            const std::size_t start) {
            auto end = start + 1;
            if (end == line.size()) {
                return start;
            }
            if (line[end] == '{' && end + 1 < line.size()) {
                const auto close = line.find('}', end + 1);
                return close == std::string_view::npos ? start : close + 1;
            }
            if (std::string_view{"0123456789@*#?$!-"}.contains(line[end])) {
                return end + 1;
            }
            if (!isNameStart(line[end])) {
                return start;
            }
            while (end < line.size() && isNameChar(line[end])) {
                ++end;
            }
            return end;
        }
    }

    std::uint32_t ShellSyntaxHighlighter::tokenize(
        const std::string &line,
        const std::uint32_t state,
        std::vector<Token> &tokens) const {
        static constexpr auto keywords = std::array<std::string_view, 19>{
            "if",
            "then",
            "elif",
            "else",
            "fi",
            "for",
            "in",
            "do",
            "done",
            "while",
            "until",
            "case",
            "esac",
            "function",
            "select",
            "time",
            "coproc",
            "{",
            "}"};
        static constexpr auto builtins = std::array<std::string_view, 23>{
            "break",  "cd",     "command", "continue", "echo", "eval",     "exec",   "exit",
            "export", "local",  "printf",  "pwd",      "read", "readonly", "return", "set",
            "shift",  "source", "test",    "trap",     "type", "unset",    "wait"};
        const auto text = std::string_view{line};
        if (state == STATE_NONE && text.starts_with("#!")) {
            tokens.push_back({0, text.size(), TokenType::PREPROCESSOR});
            return STATE_NONE;
        }

        auto quote = static_cast<char>(state);
        auto index = std::size_t{0};
        auto stringStart = std::size_t{0};
        auto wordStart = state == STATE_NONE;
        while (index < text.size()) {
            const auto c = text[index];
            if (c == '\\' && quote != '\'') {
                index = std::min(index + 2, text.size());
                wordStart = false;
                continue;
            }
            if (c == '$' && quote != '\'') {
                const auto end = variableEnd(text, index);
                if (end != index) {
                    if (quote != 0 && stringStart < index) {
                        tokens.push_back({stringStart, index - stringStart, TokenType::STRING});
                    }
                    tokens.push_back({index, end - index, TokenType::CONSTANT});
                    index = end;
                    stringStart = end;
                    wordStart = false;
                    continue;
                }
            }
            if (quote != 0) {
                ++index;
                if (c == quote) {
                    tokens.push_back({stringStart, index - stringStart, TokenType::STRING});
                    quote = 0;
                }
                continue;
            }
            if (c == '#' && wordStart) {
                tokens.push_back({index, text.size() - index, TokenType::COMMENT});
                return STATE_NONE;
            }
            if (c == '\'' || c == '"' || c == '`') {
                quote = c;
                stringStart = index++;
                wordStart = false;
                continue;
            }
            if (std::isspace(static_cast<unsigned char>(c)) != 0) {
                ++index;
                wordStart = true;
                continue;
            }
            if (operators.contains(c)) {
                tokens.push_back({index++, 1, TokenType::OPERATOR});
                wordStart = true;
                continue;
            }
            const auto start = index++;
            while (index < text.size() && !std::string_view{"\t\r\n |&;()<>\\\"'`$"}.contains(text[index])) {
                ++index;
            }
            if (wordStart) {
                const auto word = text.substr(start, index - start);
                if (std::ranges::contains(keywords, word)) {
                    tokens.push_back({start, word.size(), TokenType::KEYWORD});
                } else if (std::ranges::contains(builtins, word)) {
                    tokens.push_back({start, word.size(), TokenType::BUILTIN});
                }
            }
            wordStart = false;
        }
        if (quote != 0 && stringStart < text.size()) {
            tokens.push_back({stringStart, text.size() - stringStart, TokenType::STRING});
        }
        return static_cast<std::uint32_t>(quote);
    }
}
