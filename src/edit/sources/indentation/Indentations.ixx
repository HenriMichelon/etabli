export module etabli.edit.sources.indentations;
import std;
import etabli.edit.sources.indentation;
export namespace etabli::edit {
    class Indentations {
    public:
        static void add(const std::shared_ptr<IndentationRules> &rules);

        static void remove(const std::string &language);

        static std::shared_ptr<IndentationRules> byLanguage(const std::string &language);

    private:
        static std::vector<std::shared_ptr<IndentationRules>> &registry();
    };

}
