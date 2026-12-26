module etabli.edit.sources.indentation_slang;

namespace etabli::edit {

    bool SlangIndentationRules::shouldIndentAfter(const std::string_view code) const {
        return shouldIndentAfterCStyle(code, true);
    }

    bool SlangIndentationRules::shouldOutdent(const std::string_view code) const { return shouldOutdentBrackets(code); }

}
