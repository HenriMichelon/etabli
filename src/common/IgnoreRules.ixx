export module etabli.ignore_rules;
import std;

export namespace etabli {

    /**
     * .gitignore/.lysaignore rules
     */
    class IgnoreRules {
    public:
        /** Parsed rules */
        struct Rule {
            std::string pattern;
            bool negated{false};
            bool directoryOnly{false};
            bool anchored{false};
        };

        /** Parse lines including comments, escapes, !, /, *, **, ?, and brackets */
        IgnoreRules(const std::vector<std::string> &lines = {});

        /** Test a relative path */
        bool isIgnored(
            std::string_view path,
            bool directory) const;

        /** Match a glob  */
        static bool matchGlob(
            std::string_view pattern,
            std::string_view path);

        /** Access parsed rules in their original order */
        const std::vector<Rule> &getRules() const { return rules; }

        /** Evaluate parsed rules */
        static bool isIgnored(
            std::string_view path,
            bool directory,
            const std::vector<Rule> &rules);

    private:
        std::vector<Rule> rules;

        static bool matchesEntry(
            std::string_view path,
            bool directory,
            const std::vector<Rule> &rules);
    };
}
