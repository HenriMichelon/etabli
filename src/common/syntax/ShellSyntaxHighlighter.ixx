export module etabli.syntax_shell;

import std;
import etabli.syntax;

export namespace etabli {

    class ShellSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(
            const std::string &line,
            std::uint32_t state,
            std::vector<Token> &tokens) const override;

    private:
        const std::string language{"Shell"};
        const std::vector<std::string> extensions{"sh", "bash", "zsh", "fish"};
        const std::string lineComment{"#"};
    };

}
