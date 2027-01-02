export module etabli.syntax_power_shell;

import std;
import etabli.syntax;

export namespace etabli {

    class PowerShellSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::string &getLineComment() const override { return lineComment; }

        const BlockComment &getBlockComment() const override { return blockComment; }

        std::uint32_t tokenize(
            const std::string &line,
            std::uint32_t state,
            std::vector<Token> &tokens) const override;

    private:
        const std::string language{"PowerShell"};
        const std::vector<std::string> extensions{"ps1"};
        const std::string lineComment{"#"};
        const BlockComment blockComment{"<#", "#>"};
    };

}
