export module etabli.edit.sources.indentation_dart;

import std;
import etabli.edit.sources.indentation;

export namespace etabli::edit {

    class DartIndentationRules : public IndentationRules {
    public:
        const std::string &getLanguage() const override { return language; }

        bool shouldIndentAfter(std::string_view code) const override;

        bool shouldOutdent(std::string_view code) const override;

    private:
        const std::string language{"Dart"};
    };

}
