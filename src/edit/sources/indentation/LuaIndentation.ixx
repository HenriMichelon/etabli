export module etabli.edit.sources.indentation_lua;

import std;
import etabli.edit.sources.indentation;

export namespace etabli::edit {

    class LuaIndentationRules : public IndentationRules {
    public:
        const std::string &getLanguage() const override { return language; }

        bool shouldIndentAfter(std::string_view code) const override;

        bool shouldOutdent(std::string_view code) const override;

    private:
        static bool endsWithWord(std::string_view text,
                                 std::string_view word);
        static bool containsWord(std::string_view text,
                                 std::string_view word);

        const std::string language{"Lua"};
    };

}
