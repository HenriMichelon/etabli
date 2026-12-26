export module etabli.edit.sources.syntax_highlighters;
import std;
import etabli.edit.sources.syntax;
export namespace etabli::edit {
    class SyntaxHighlighters {
    public:
        static std::map<std::string, std::string> extensionAssociations;

        static std::map<std::string, std::string> fileNameAssociations;

        static void add(const std::shared_ptr<SyntaxHighlighter> &highlighter);

        static void remove(const std::string &language);

        static std::shared_ptr<SyntaxHighlighter> byLanguage(const std::string &language);

        static std::shared_ptr<SyntaxHighlighter> byFileName(const std::string &fileName);

        static std::vector<std::string> getLanguages();

        static const std::vector<std::shared_ptr<SyntaxHighlighter>> &getAll() { return registry(); }

    private:
        static std::vector<std::shared_ptr<SyntaxHighlighter>> &registry();
    };

}
