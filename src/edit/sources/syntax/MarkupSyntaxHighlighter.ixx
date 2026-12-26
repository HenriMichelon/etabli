export module etabli.edit.sources.syntax_markup;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class MarkupSyntaxHighlighter : public SyntaxHighlighter {
    public:
        std::uint32_t tokenize(const std::string &line,
                               std::uint32_t state,
                               std::vector<Token> &tokens) const override;

    protected:
        enum Mode : std::uint32_t {
            CONTENT = 0,
            COMMENT = 1,
            CDATA = 2,
            TAG = 3,
        };

    private:
        static std::size_t scanComment(const std::string &line,
                                       std::size_t index,
                                       std::vector<Token> &tokens,
                                       Mode &mode);

        static std::size_t scanCData(const std::string &line,
                                     std::size_t index,
                                     std::vector<Token> &tokens,
                                     Mode &mode);

        static std::size_t scanTagBody(const std::string &line,
                                       std::size_t index,
                                       std::vector<Token> &tokens,
                                       Mode &mode);

        static std::size_t scanContent(const std::string &line,
                                       std::size_t index,
                                       std::vector<Token> &tokens,
                                       Mode &mode);
    };

}
