export module etabli.edit.sources.syntax_json;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class JsonSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    private:
        const std::string language{"JSON"};
        const std::vector<std::string> extensions{"json"};

        static std::size_t scanString(const std::string &line,
                                      std::size_t index,
                                      bool &unterminated);

        static std::size_t scanNumber(const std::string &line,
                                      std::size_t index,
                                      bool &malformed);

        static bool isMemberName(const std::string &line,
                                 std::size_t index);
    };

}
