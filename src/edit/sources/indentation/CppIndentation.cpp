module etabli.edit.sources.indentation_cpp;

namespace etabli::edit {

    bool CppIndentationRules::shouldIndentAfter(const std::string_view code) const {
        return shouldIndentAfterCStyle(code, false);
    }

    bool CppIndentationRules::shouldOutdent(const std::string_view code) const { return shouldOutdentBrackets(code); }

}
