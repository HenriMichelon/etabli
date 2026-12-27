module etabli.edit.ignore_rules;

import std;
import etabli.ignore_rules;

namespace etabli::edit {
    IgnoreRules::IgnoreRules(std::filesystem::path root) : root{std::move(root)} { reload(); }

    void IgnoreRules::reload() {
        std::vector<std::string> lines;
        std::vector<std::string> gitPatterns;
        treePatterns.clear();
        const auto append = [&lines](const std::filesystem::path &file, std::vector<std::string> &patterns) {
            std::ifstream input{file};
            for (std::string line; std::getline(input, line);) {
                lines.push_back(line);
                patterns.push_back(std::move(line));
            }
        };
#ifdef _WIN32
        const auto home = std::getenv("USERPROFILE");
#else
        const auto home = std::getenv("HOME");
#endif
        if (home && *home) {
            append(std::filesystem::path{home} / ".editignore", treePatterns);
            append(std::filesystem::path{home} / ".gitignore", gitPatterns);
        }
        if (!root.empty()) {
            append(root / ".gitignore", gitPatterns);
            append(root / ".editignore", treePatterns);
        }
        const std::initializer_list<std::string>
            exclusions{".git", ".edit", ".lysa", "/shaders/", "build-*/", "cmake-build-*/"};
        lines.insert(lines.end(), exclusions);
        treePatterns.insert(treePatterns.end(), exclusions);
        rules = etabli::IgnoreRules{lines};
        treeRules = etabli::IgnoreRules{treePatterns};
        gitRules = etabli::IgnoreRules{gitPatterns};
    }

    bool IgnoreRules::isHiddenInTree(
        const std::string_view path,
        const bool directory) const {
        return treeRules.isIgnored(path, directory);
    }

    bool IgnoreRules::matchesGitIgnore(
        const std::string_view path,
        const bool directory) const {
        return gitRules.isIgnored(path, directory);
    }

    bool IgnoreRules::isIgnored(
        const std::string_view path,
        const bool directory) const {
        return rules.isIgnored(path, directory);
    }
}
