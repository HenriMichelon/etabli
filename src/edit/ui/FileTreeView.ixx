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

export module etabli.edit.ui.file_tree_view;

import std;
import etabli.geometry_2d;
import etabli.types;
import etabli.window_event;
import etabli.edit.ignore_rules;
import etabli.ui.tree_view;

export namespace etabli::edit {
    struct FileTreeEntry {
        std::filesystem::path path;
        bool directory;
    };

    class FileTreeView : public ui::TreeView {
    public:
        void eventAttach() override;
        void eventDetach() override;
        void eventMouseLeave() override;
        void eventLostFocus() override;
        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;
        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override;
        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;
        void setRoot(
            const std::filesystem::path &root,
            std::shared_ptr<const IgnoreRules> rules,
            std::set<std::filesystem::path> expandedDirectories);
        std::set<std::filesystem::path> getExpandedDirectories() const;
        void setNameFilter(const std::string &text);
        void setIgnorePatterns(std::shared_ptr<const IgnoreRules> rules);
        void refreshDirectories(const std::set<std::filesystem::path> &directories);
        void refreshLoadedDirectories();
        void setAllExpanded(bool expanded);

    private:
        std::filesystem::path root;
        std::map<std::filesystem::path, Color> gitColors;
        std::vector<std::shared_ptr<Item>> contextSelection;
        std::shared_ptr<const IgnoreRules> ignores;
        std::map<std::filesystem::path, std::size_t> pending;
        std::set<std::filesystem::path> loaded;
        std::set<std::filesystem::path> pendingExpansion;
        std::size_t nextRequest{0};
        bool expandingAll{false};
        Point2D dragOrigin;
        std::vector<std::filesystem::path> dragPaths;
        MouseCursor dragCursor{MouseCursor::arrow};

        void cancelDrag();
        std::filesystem::path dropDirectory(
            float x,
            float y) const;

        void updateGitColors(const std::list<std::shared_ptr<Item>> &items) const;
        Color entryColor(const FileTreeEntry &entry) const;
        void requestListing(const std::filesystem::path &directory);
        void acceptListing(
            const std::filesystem::path &directory,
            std::size_t request,
            const std::vector<FileTreeEntry> &entries);
        void expandDirectories(const std::list<std::shared_ptr<Item>> &items);
        void loadFilterDirectories(const std::list<std::shared_ptr<Item>> &items);
        void forgetDirectory(const std::filesystem::path &directory);
        std::shared_ptr<Item> findDirectory(const std::filesystem::path &directory) const;
    };
}
