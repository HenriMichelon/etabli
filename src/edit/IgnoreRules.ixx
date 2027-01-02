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
