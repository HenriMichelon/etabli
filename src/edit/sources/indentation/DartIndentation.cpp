module etabli.edit.sources.indentation_dart;

import std;
import etabli.edit.sources.indentation;

namespace etabli::edit {

    bool DartIndentationRules::shouldIndentAfter(const std::string_view code) const {
        const auto content = trimIndentationCode(code);
        return content.ends_with('{') || content.ends_with('(') || content.ends_with('[') || content.ends_with("=>") ||
               (content.ends_with(':') && (startsWithWord(content, "case") || startsWithWord(content, "default")));
    }

    bool DartIndentationRules::shouldOutdent(const std::string_view code) const { return shouldOutdentBrackets(code); }

}
