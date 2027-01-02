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

export module etabli.edit.ui.panel.filesystem;

import std;
import etabli.edit.ignore_rules;
import etabli.edit.ui.file_tree_view;
import etabli.edit.ui.theme;
import etabli.ui.core;
import etabli.ui.tooltip;

export namespace etabli::edit {
    class FileSystemPanel : public ui::Widget {
    public:
        FileSystemPanel(
            const Theme &theme,
            ui::TooltipManager &tooltips);
        void eventAttach() override;
        void setRoot(
            const std::filesystem::path &root,
            std::shared_ptr<const IgnoreRules> rules,
            std::set<std::filesystem::path> expandedDirectories);
        std::set<std::filesystem::path> getExpandedDirectories() const;
        void setIgnorePatterns(std::shared_ptr<const IgnoreRules> rules);
        void refreshDirectories(const std::set<std::filesystem::path> &directories);
        void refreshLoadedDirectories();
        void setAllExpanded(bool expanded);

    private:
        const Theme &theme;
        ui::TooltipManager &tooltips;
        std::shared_ptr<FileTreeView> tree;
    };
}
