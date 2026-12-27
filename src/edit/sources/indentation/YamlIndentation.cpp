module etabli.edit.sources.indentation_yaml;

import std;
import etabli.edit.sources.indentation;
import etabli.edit.sources.syntax;
import etabli.edit.sources.syntax_yaml;

namespace etabli::edit {

    bool YamlIndentationRules::shouldIndentAfter(const std::string_view code) const {
        static const YamlSyntaxHighlighter highlighter;
        std::vector<Token> tokens;
        highlighter.tokenize(std::string{code}, SyntaxHighlighter::STATE_NONE, tokens);
        while (!tokens.empty() &&
               (tokens.back().type == TokenType::COMMENT || tokens.back().type == TokenType::BUILTIN)) {
            const auto &token = tokens.back();
            if (token.type == TokenType::BUILTIN && code[token.start] == '*') {
                return false;
            }
            tokens.pop_back();
        }
        if (tokens.empty() || tokens.back().type != TokenType::OPERATOR) {
            return false;
        }
        const auto indicator = code[tokens.back().start];
        return std::string_view{":-?|>[{"}.find(indicator) != std::string_view::npos;
    }

    bool YamlIndentationRules::shouldOutdent(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return content.starts_with(']') || content.starts_with('}');
    }

}
