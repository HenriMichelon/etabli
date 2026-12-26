export module etabli.edit.sources.indentation;

import std;

export namespace etabli::edit {

    class IndentationRules {
    public:
        virtual ~IndentationRules() = default;

        virtual const std::string &getLanguage() const = 0;

        virtual bool shouldIndentAfter(std::string_view code) const = 0;

        virtual bool shouldOutdent(std::string_view code) const = 0;

    protected:
        static bool isWordChar(char c);
        static bool startsWithWord(std::string_view text,
                                   std::string_view word);
        static bool shouldIndentAfterCStyle(std::string_view code,
                                            bool slang);
        static bool shouldOutdentBrackets(std::string_view code);
    };

    inline std::string_view trimIndentationCode(std::string_view code) {
        const auto first = code.find_first_not_of(" \t\r\n\v\f");
        if (first == std::string_view::npos) {
            return {};
        }
        return code.substr(first, code.find_last_not_of(" \t\r\n\v\f") - first + 1);
    }
}
