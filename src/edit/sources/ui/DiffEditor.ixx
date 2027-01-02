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

export module etabli.edit.sources.diff_editor;

import std;
import etabli.edit.ui.theme;
import etabli.ui.core;
import etabli.ui.tree_view;

export namespace etabli::edit {
    class DiffEditor : public ui::Widget {
    public:
        DiffEditor(
            const std::filesystem::path &file,
            const Theme &theme);

        void setDiff(const std::string &diff);
        void compareDisk(
            std::string_view disk,
            std::string_view buffer);

    private:
        const Theme &theme;
        std::shared_ptr<ui::TreeView> lines;
    };
}
