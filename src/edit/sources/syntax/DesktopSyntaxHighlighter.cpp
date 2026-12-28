module etabli.edit.sources.syntax_desktop;

import std;
import etabli.edit.sources.syntax;

namespace etabli::edit {
    std::uint32_t DesktopSyntaxHighlighter::tokenize(
        const std::string &line,
        std::uint32_t,
        std::vector<Token> &tokens) const {
        constexpr auto whitespace = " \t\r";
        const auto start = line.find_first_not_of(whitespace);
        if (start == std::string::npos) {
            return STATE_NONE;
        }

        const auto end = line.find_last_not_of(whitespace) + 1;
        if (line[start] == '#') {
            tokens.push_back({start, end - start, TokenType::COMMENT});
            return STATE_NONE;
        }
        if (line[start] == '[' && line[end - 1] == ']') {
            tokens.push_back({start, end - start, TokenType::KEYWORD});
            return STATE_NONE;
        }

        const auto equals = line.find('=', start);
        if (equals == std::string::npos || equals == start) {
            return STATE_NONE;
        }

        const auto keyEnd = line.find_last_not_of(whitespace, equals - 1) + 1;
        tokens.push_back({start, keyEnd - start, TokenType::CONSTANT});
        tokens.push_back({equals, 1, TokenType::OPERATOR});
        const auto valueStart = line.find_first_not_of(whitespace, equals + 1);
        if (valueStart != std::string::npos) {
            tokens.push_back({valueStart, end - valueStart, TokenType::STRING});
        }
        return STATE_NONE;
    }
}
