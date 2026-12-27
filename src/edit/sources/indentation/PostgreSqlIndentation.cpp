module etabli.edit.sources.indentation_postgre_sql;

import std;
import etabli.edit.sources.indentation;

namespace etabli::edit {

    bool PostgreSqlIndentationRules::shouldIndentAfter(const std::string_view code) const {
        auto content = std::string{trimIndentationCode(code)};
        std::ranges::transform(content, content.begin(), [](const unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (content.ends_with('(') || content.ends_with('[')) {
            return true;
        }

        static constexpr auto clauses = std::to_array<std::string_view>(
            {"select",
             "from",
             "where",
             "having",
             "group by",
             "order by",
             "values",
             "returning",
             "set",
             "case",
             "declare",
             "begin",
             "loop",
             "else",
             "exception"});
        if (std::ranges::find(clauses, content) != clauses.end()) {
            return true;
        }

        const auto lastWord = std::string_view{content}.substr(content.find_last_of(" \t") + 1);
        return lastWord == "then" || lastWord == "loop" || (lastWord == "case" && !startsWithWord(content, "end"));
    }

    bool PostgreSqlIndentationRules::shouldOutdent(const std::string_view code) const {
        if (shouldOutdentBrackets(code)) {
            return true;
        }
        auto content = std::string{trimIndentationCode(code)};
        std::ranges::transform(content, content.begin(), [](const unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return startsWithWord(content, "end") || startsWithWord(content, "else") || startsWithWord(content, "elsif") ||
               startsWithWord(content, "exception");
    }

}
