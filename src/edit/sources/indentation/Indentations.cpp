/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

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
