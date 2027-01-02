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

module etabli.edit.sources.syntax_highlighters;
import etabli.utils;
namespace etabli::edit {
    void SyntaxHighlighters::add(const std::shared_ptr<SyntaxHighlighter> &highlighter) {
        if (highlighter == nullptr) {
            return;
        }
        remove(highlighter->getLanguage());
        registry().push_back(highlighter);
    }

    void SyntaxHighlighters::remove(const std::string &language) {
        std::erase_if(registry(),
                      [&language](const auto &highlighter) { return highlighter->getLanguage() == language; });
    }

    std::shared_ptr<SyntaxHighlighter> SyntaxHighlighters::byLanguage(const std::string &language) {
        const auto it = std::ranges::find_if(registry(), [&language](const auto &highlighter) {
            return highlighter->getLanguage() == language;
        });
        return it == registry().end() ? nullptr : *it;
    }

    std::map<std::string, std::string> SyntaxHighlighters::extensionAssociations;
    std::map<std::string, std::string> SyntaxHighlighters::fileNameAssociations;

    std::shared_ptr<SyntaxHighlighter> SyntaxHighlighters::byFileName(const std::string &fileName) {
        const auto separator = fileName.find_last_of("/\\");
        const auto basename = etabli::to_lower(separator == std::string::npos ? fileName
                                                                              : fileName.substr(separator + 1));
        if (const auto found = fileNameAssociations.find(basename); found != fileNameAssociations.end()) {
            if (const auto syntax = byLanguage(found->second)) {
                return syntax;
            }
        }
        auto extension = etabli::to_lower(std::filesystem::path(basename).extension().string());

        if (extension.empty() && basename.starts_with('.') && basename.size() > 1) {
            extension = basename;
        }
        if (!extension.empty()) {
            const auto found = extensionAssociations.find(extension.substr(1));
            if (found != extensionAssociations.end()) {
                if (const auto syntax = byLanguage(found->second)) {
                    return syntax;
                }
            }
        }
        const auto it = std::ranges::find_if(registry(), [&fileName](const auto &highlighter) {
            return highlighter->matches(fileName);
        });
        return it == registry().end() ? nullptr : *it;
    }

    std::vector<std::string> SyntaxHighlighters::getLanguages() {
        auto languages = std::vector<std::string>{};
        languages.reserve(registry().size());
        for (const auto &highlighter : registry()) {
            languages.push_back(highlighter->getLanguage());
        }
        return languages;
    }

    std::vector<std::shared_ptr<SyntaxHighlighter>> &SyntaxHighlighters::registry() {
        static auto highlighters = std::vector<std::shared_ptr<SyntaxHighlighter>>{};
        return highlighters;
    }
}
