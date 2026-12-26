export module etabli.edit.ignore_rules;

import std;
import etabli.ignore_rules;

export namespace etabli::edit {
    class IgnoreRules {
    public:
        IgnoreRules(std::filesystem::path root);

        void reload();
        const std::vector<std::string> &getPatterns() const { return patterns; }
        bool isIgnored(
            std::string_view path,
            bool directory) const;

    private:
        std::filesystem::path root;
        std::vector<std::string> patterns;
        etabli::IgnoreRules rules;
    };
}
