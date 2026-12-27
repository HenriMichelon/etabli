module etabli.edit.sources.indentation_go_mod;

import std;
import etabli.edit.sources.indentation;

namespace etabli::edit {

    bool GoModIndentationRules::shouldIndentAfter(const std::string_view code) const {
        return trimIndentationCode(code).ends_with('(');
    }

    bool GoModIndentationRules::shouldOutdent(const std::string_view code) const {
        return trimIndentationCode(code).starts_with(')');
    }

}
