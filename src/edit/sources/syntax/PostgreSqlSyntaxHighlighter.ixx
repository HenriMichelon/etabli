export module etabli.edit.sources.syntax_postgre_sql;

import std;
import etabli.edit.sources.syntax;

export namespace etabli::edit {

    class PostgreSqlSyntaxHighlighter : public SyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const std::string &getLineComment() const override { return lineComment; }

        std::uint32_t tokenize(
            const std::string &line,
            std::uint32_t state,
            std::vector<Token> &tokens) const override;

    private:
        const std::string language{"PostgreSQL"};
        mutable std::mutex stateMutex;
        mutable std::vector<std::tuple<std::string, bool, std::uint32_t>> dollarStates;
        mutable std::map<std::tuple<std::string, bool, std::uint32_t>, std::uint32_t> dollarStateIds;
        const std::string lineComment{"--"};
        const std::vector<std::string> extensions{"sql", "pgsql", "psql"};
    };

}
