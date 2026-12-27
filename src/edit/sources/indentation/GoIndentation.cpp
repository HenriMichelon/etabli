module etabli.edit.sources.indentation_go;

import std;
import etabli.edit.sources.indentation;

namespace etabli::edit {

    bool GoIndentationRules::shouldIndentAfter(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return content.ends_with('{') || content.ends_with('(') || content.ends_with('[') ||
               (content.ends_with(':') && (startsWithWord(content, "case") ||
                                           trimIndentationCode(content.substr(0, content.size() - 1)) == "default"));
    }

    bool GoIndentationRules::shouldOutdent(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return shouldOutdentBrackets(content) ||
               (content.ends_with(':') && (startsWithWord(content, "case") ||
                                           trimIndentationCode(content.substr(0, content.size() - 1)) == "default"));
    }

}
