export module etabli.edit.sources.syntax_xml;

import std;
import etabli.edit.sources.syntax;
import etabli.edit.sources.syntax_markup;

export namespace etabli::edit {

    class XmlSyntaxHighlighter : public MarkupSyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const BlockComment &getBlockComment() const override { return blockComment; }

    private:
        const std::string language{"XML"};
        const std::vector<std::string> extensions{
            "xml", "xsd", "xsl", "xslt", "xaml", "resx", "rss", "atom", "plist", "csproj", "vcxproj"};
        const BlockComment blockComment{"<!--", "-->"};
    };

}
