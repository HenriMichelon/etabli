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

export module etabli.edit.ui.panel.git;

import std;
import etabli.edit.git_helper;
import etabli.edit.ui.theme;
import etabli.geometry_2d;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.modal_dialog;
import etabli.ui.popup;
import etabli.ui.tooltip;
import etabli.ui.tree_view;

export namespace etabli::edit {

    class GitPanel : public ui::Widget {
    public:
        using OpenFile = std::function<void(const std::filesystem::path &, std::size_t)>;

        GitPanel(
            const Theme &theme,
            ui::TooltipManager &tooltips,
            const std::filesystem::path &directory,
            OpenFile openFile);
        void eventAttach() override;
        void eventDetach() override;
        void reload();

    private:
        using Action = GitHelper::Action;

        struct Repository {
            GitHelper::Repository status;
            std::set<std::string> selected;
            bool available{};
            bool remoteSelected{};
        };

        struct Row {
            std::size_t repository;
            std::optional<std::size_t> entry;
        };

        const Theme &theme;
        ui::TooltipManager &tooltips;
        std::filesystem::path projectDirectory;
        OpenFile openFile;
        GitHelper git;
        std::vector<Repository> repositories;
        std::size_t activeRepository{};
        std::size_t generation{};
        bool busy{};
        bool pending{};
        bool loading{};
        std::shared_ptr<ui::Button> refreshButton;
        std::shared_ptr<ui::TreeView> tree;
        std::shared_ptr<ui::Button> selectAllButton;
        std::shared_ptr<ui::Button> tagButton;
        std::array<std::shared_ptr<ui::Button>, 5> actionButtons;
        std::shared_ptr<ui::ModalDialog> dialog;

        void loadStatus(std::size_t index);
        void drawChanges();
        void publishFileColors() const;
        std::shared_ptr<ui::TreeView::Item> addRow(
            const std::shared_ptr<ui::TreeView::Item> &parent,
            const std::string &text,
            bool checked,
            bool enabled,
            std::function<void(bool)> change,
            std::optional<Color> color = std::nullopt) const;
        void updateButtons();
        void selectAll();
        std::vector<GitHelper::Entry> selectedEntries(Action action) const;
        void startAction(Action action);
        void runAction(
            Action action,
            const std::vector<GitHelper::Entry> &entries,
            std::string message = {});
        void runRemote(
            Action action,
            std::size_t index);
        void finish(bool refresh);
        void report(
            const GitHelper::Result &result,
            bool reportSuccess = false) const;

        void showDialog(const std::shared_ptr<ui::ModalDialog> &value);
        void closeDialog();
        std::optional<std::size_t> selectedTagRepository() const;
        void loadTags();
        void tagDialog(
            const std::filesystem::path &root,
            const std::string &tags);
        void pushTag(
            const std::filesystem::path &root,
            const std::string &name);
        void commitDialog(std::vector<GitHelper::Entry> entries);
        void restoreDialog(std::vector<GitHelper::Entry> entries);
        void openDiff(const Row &row);
        std::shared_ptr<ui::Popup> fileMenu(
            const std::shared_ptr<ui::TreeView::Item> &item,
            float x,
            float y);
        void fileAction(
            const Row &row,
            bool ignore);
    };

}
