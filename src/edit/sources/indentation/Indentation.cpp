module etabli.edit.sources.indentation;

namespace etabli::edit {

    bool IndentationRules::isWordChar(const char c) {
        return (c == '_') || (std::isalnum(static_cast<unsigned char>(c)) != 0);
    }

    bool IndentationRules::startsWithWord(const std::string_view text,
                                          const std::string_view word) {
        return text.starts_with(word) && ((text.size() == word.size()) || !isWordChar(text[word.size()]));
    }

    bool IndentationRules::shouldIndentAfterCStyle(const std::string_view code,
                                                   const bool slang) {
        const auto content = trimIndentationCode(code);
        if (content.empty() || (slang && content.starts_with('#'))) {
            return false;
        }
        const auto last = content.back();
        if ((last == '{') || (last == '(') || (last == '[')) {
            return true;
        }
        if (last == ':') {
            return startsWithWord(content, "case") || startsWithWord(content, "default") ||
                   startsWithWord(content, "public") || startsWithWord(content, "protected") ||
                   startsWithWord(content, "private");
        }
        if ((content == "else") || (content == "do") || (content == "try")) {
            return true;
        }
        if (last == ')') {
            return startsWithWord(content, "if") || startsWithWord(content, "for") ||
                   startsWithWord(content, "while") || startsWithWord(content, "switch") ||
                   startsWithWord(content, "catch") || startsWithWord(content, "else") ||
                   (slang && startsWithWord(content, "__target_switch"));
        }
        return std::string_view{"=+-*/%&|^!<>?,\\"}.find(last) != std::string_view::npos;
    }

    bool IndentationRules::shouldOutdentBrackets(const std::string_view code) {
        const auto content = trimIndentationCode(code);
        return !content.empty() && (std::string_view{"}])"}.find(content.front()) != std::string_view::npos);
    }

}
