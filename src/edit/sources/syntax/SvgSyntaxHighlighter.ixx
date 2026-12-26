export module etabli.edit.sources.syntax_svg;

import std;
import etabli.edit.sources.syntax;
import etabli.edit.sources.syntax_markup;

export namespace etabli::edit {

    class SvgSyntaxHighlighter : public MarkupSyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const BlockComment &getBlockComment() const override { return blockComment; }

    private:
        const std::string language{"SVG"};
        const std::vector<std::string> extensions{"svg"};
        const BlockComment blockComment{"<!--", "-->"};
    };

}
