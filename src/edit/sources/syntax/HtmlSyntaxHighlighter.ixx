export module etabli.edit.sources.syntax_html;

import std;
import etabli.edit.sources.syntax;
import etabli.edit.sources.syntax_markup;

export namespace etabli::edit {

    class HtmlSyntaxHighlighter : public MarkupSyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const BlockComment &getBlockComment() const override { return blockComment; }

    private:
        const std::string language{"HTML"};
        const std::vector<std::string> extensions{"html", "htm", "xhtml"};
        const BlockComment blockComment{"<!--", "-->"};
    };

}
