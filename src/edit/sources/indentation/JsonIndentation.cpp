module etabli.edit.sources.indentation_json;

namespace etabli::edit {

    bool JsonIndentationRules::shouldIndentAfter(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return !content.empty() && ((content.back() == '{') || (content.back() == '['));
    }

    bool JsonIndentationRules::shouldOutdent(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return !content.empty() && ((content.front() == '}') || (content.front() == ']'));
    }

}
