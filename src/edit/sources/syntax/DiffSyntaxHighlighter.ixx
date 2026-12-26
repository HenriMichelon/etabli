export module etabli.edit.sources.syntax_diff;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class DiffSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    private:
        const std::string language{"Diff"};
        const std::vector<std::string> extensions{"diff", "patch"};
    };

}
