export module etabli.edit.sources.syntax_env;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class EnvSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::vector<std::string> &getFileNames() const override { return fileNames; }

        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(
            const std::string &line,
            std::uint32_t state,
            std::vector<Token> &tokens) const override;

    private:
        const std::string language{"Dotenv"};
        const std::string lineComment{"#"};
        const std::vector<std::string> extensions{"env"};
        const std::vector<std::string> fileNames{
            ".env.local",
            ".env.example",
            ".env.sample",
            ".env.template",
            ".env.development",
            ".env.development.local",
            ".env.production",
            ".env.production.local",
            ".env.test",
            ".env.test.local",
            ".env.staging",
            ".env.staging.local"};
    };

}
