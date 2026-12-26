module etabli.edit.sources.syntax_diff;

namespace etabli::edit {

    std::uint32_t DiffSyntaxHighlighter::tokenize(const std::string &line,
                                                  std::uint32_t,
                                                  std::vector<Token> &tokens) const {
        if (line.empty()) {
            return STATE_NONE;
        }

        auto type = TokenType::TEXT;
        if (line.starts_with("diff ") || line.starts_with("Index: ") || line.starts_with("--- ") ||
            line.starts_with("---\t") || line.starts_with("+++ ") || line.starts_with("+++\t")) {
            type = TokenType::PREPROCESSOR;
        } else if (line.starts_with("@@")) {
            type = TokenType::TYPE;
        } else if (line[0] == '+') {
            type = TokenType::STRING;
        } else if (line[0] == '-') {
            type = TokenType::ERROR;
        } else if (line.starts_with("\\ ") || line.starts_with("index ") || line.starts_with("old mode ") ||
                   line.starts_with("new mode ") || line.starts_with("new file mode ") ||
                   line.starts_with("deleted file mode ") || line.starts_with("similarity index ") ||
                   line.starts_with("dissimilarity index ") || line.starts_with("rename from ") ||
                   line.starts_with("rename to ") || line.starts_with("copy from ") || line.starts_with("copy to ") ||
                   line.starts_with("Binary files ") || line == "GIT binary patch") {
            type = TokenType::COMMENT;
        }
        if (type != TokenType::TEXT) {
            tokens.push_back({0, line.size(), type});
        }
        return STATE_NONE;
    }

}
