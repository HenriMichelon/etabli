export module etabli.edit.ignore_rules;

import std;
import etabli.ignore_rules;

export namespace etabli::edit {
    class IgnoreRules {
    public:
        IgnoreRules(std::filesystem::path root);

        void reload();
        const std::vector<std::string> &getTreePatterns() const { return treePatterns; }
        bool isHiddenInTree(
            std::string_view path,
            bool directory) const;
        bool matchesGitIgnore(
            std::string_view path,
            bool directory) const;
        bool isIgnored(
            std::string_view path,
            bool directory) const;

    private:
        std::filesystem::path root;
        std::vector<std::string> treePatterns;
        etabli::IgnoreRules treeRules;
        etabli::IgnoreRules gitRules;
        etabli::IgnoreRules rules;
    };
}
