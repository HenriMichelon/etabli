module etabli.edit.sources.indentations;
import etabli.edit.sources.indentation;
namespace etabli::edit {
    void Indentations::add(const std::shared_ptr<IndentationRules> &rules) {
        if (rules == nullptr) {
            return;
        }
        remove(rules->getLanguage());
        registry().push_back(rules);
    }

    void Indentations::remove(const std::string &language) {
        std::erase_if(registry(), [&language](const auto &rules) { return rules->getLanguage() == language; });
    }

    std::shared_ptr<IndentationRules> Indentations::byLanguage(const std::string &language) {
        const auto found = std::ranges::find_if(registry(), [&language](const auto &rules) {
            return rules->getLanguage() == language;
        });
        return found == registry().end() ? nullptr : *found;
    }

    std::vector<std::shared_ptr<IndentationRules>> &Indentations::registry() {
        static auto rules = std::vector<std::shared_ptr<IndentationRules>>{};
        return rules;
    }
}
