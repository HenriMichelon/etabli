export module etabli.edit.sources.syntax_css;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class CssSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const BlockComment &getBlockComment() const override { return blockComment; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    private:
        const std::string language{"CSS"};
        const std::vector<std::string> extensions{"css"};
        const BlockComment blockComment{"/*", "*/"};

        static std::size_t scanComment(const std::string &line,
                                       std::size_t index,
                                       std::vector<Token> &tokens,
                                       bool &inComment);
    };

}
