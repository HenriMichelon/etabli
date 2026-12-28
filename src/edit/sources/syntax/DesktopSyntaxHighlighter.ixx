export module etabli.edit.sources.syntax_desktop;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {
    class DesktopSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(
            const std::string &line,
            std::uint32_t state,
            std::vector<Token> &tokens) const override;

    private:
        const std::string language{"Desktop Entry"};
        const std::vector<std::string> extensions{"desktop"};
        const std::string lineComment{"#"};
    };
}
