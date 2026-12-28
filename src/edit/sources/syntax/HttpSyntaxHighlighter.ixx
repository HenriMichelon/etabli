export module etabli.edit.sources.syntax_http;

import std;
import etabli.edit.sources.syntax;
import etabli.edit.sources.syntax_json;

export namespace etabli::edit {
    struct HttpLogSyntax {
        std::optional<std::size_t> firstBodyLine;
        bool jsonBody{};
    };

    class HttpSyntaxHighlighter : public SyntaxHighlighter {
    public:
        HttpSyntaxHighlighter(std::optional<HttpLogSyntax> log = {}) : log{log} {}

        const std::string &getLanguage() const override { return language; }
        const std::vector<std::string> &getFileExtensions() const override { return extensions; }
        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(
            const std::string &line,
            std::uint32_t state,
            std::vector<Token> &tokens) const override;

    private:
        const std::string language{"HTTP"};
        const std::vector<std::string> extensions{"http"};
        const std::string lineComment{"#"};
        std::optional<HttpLogSyntax> log;
        JsonSyntaxHighlighter json;

        void tokenizeLog(
            const std::string &line,
            std::size_t lineNumber,
            std::vector<Token> &tokens) const;
    };
}
