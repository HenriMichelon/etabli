module etabli.edit.sources.indentation_python;

namespace etabli::edit {

    bool PythonIndentationRules::shouldIndentAfter(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        if (content.empty()) {
            return false;
        }
        const auto last = content.back();
        return (last == ':') || (last == '(') || (last == '[') || (last == '{') || (last == '\\');
    }

    bool PythonIndentationRules::shouldOutdent(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return startsWithWord(content, "elif") || startsWithWord(content, "else") ||
               startsWithWord(content, "except") || startsWithWord(content, "finally") ||
               (!content.empty() && (std::string_view{"}])"}.find(content.front()) != std::string_view::npos));
    }

}
