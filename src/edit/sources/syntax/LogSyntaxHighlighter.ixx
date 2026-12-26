export module etabli.edit.sources.syntax_log;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class LogSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::vector<std::string> &getFileNames() const override { return fileNames; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    private:
        const std::string language{"Log"};
        const std::vector<std::string> extensions{};
        const std::vector<std::string> fileNames{"log.txt"};

        static bool startsWithTimestamp(const std::string &line);
    };

}
