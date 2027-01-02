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

export module etabli.edit.ui.menu.file_tree_view;

import std;
import etabli.types;
import etabli.ui.popup;

export namespace etabli::edit {
    class FileTreeViewMenu : public ui::Popup {
    public:
        FileTreeViewMenu(
            float x,
            float y,
            unique_id windowId,
            std::filesystem::path path,
            std::filesystem::path directory,
            std::vector<std::filesystem::path> selection,
            bool isFile,
            std::function<void()> closeMenu);

        void eventAttach() override;

    private:
        unique_id windowId;
        std::filesystem::path path;
        std::filesystem::path directory;
        std::vector<std::filesystem::path> selection;
        bool isFile;
        std::function<void()> closeMenu;
    };
}
