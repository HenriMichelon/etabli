module etabli.edit.ignore_rules;

namespace etabli::edit {
    IgnoreRules::IgnoreRules(std::filesystem::path root) : root{std::move(root)} { reload(); }

    void IgnoreRules::reload() {
        std::vector<std::string> lines;
        const auto append = [&lines](const std::filesystem::path &file) {
            std::ifstream input{file};
            for (std::string line; std::getline(input, line);) {
                lines.push_back(std::move(line));
            }
        };
#ifdef _WIN32
        const auto home = std::getenv("USERPROFILE");
#else
        const auto home = std::getenv("HOME");
#endif
        if (home && *home) {
            append(std::filesystem::path{home} / ".editignore");
            append(std::filesystem::path{home} / ".gitignore");
        }
        if (!root.empty()) {
            append(root / ".gitignore");
            append(root / ".editignore");
        }
        lines.insert(lines.end(), {".git", ".edit", ".lysa", "/shaders/", "build-*/", "cmake-build-*/"});
        rules = etabli::IgnoreRules{lines};
        patterns = std::move(lines);
    }

    bool IgnoreRules::isIgnored(
        const std::string_view path,
        const bool directory) const {
        return rules.isIgnored(path, directory);
    }
}
