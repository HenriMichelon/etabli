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

export module etabli.edit.ui.panel.source_tree;

import std;
import etabli.edit.ui.source_tree_view;
import etabli.edit.ui.theme;
import etabli.types;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.popup;
import etabli.ui.tooltip;

export namespace etabli::edit {
    class SourceTreePanel : public ui::Widget {
    public:
        SourceTreePanel(
            const Theme &theme,
            const Preferences &preferences,
            ui::TooltipManager &tooltips);

        void eventAttach() override;
        void onHide() override;
        void onDetach() override;

    private:
        const Theme &theme;
        const Preferences &preferences;
        ui::TooltipManager &tooltips;
        std::shared_ptr<SourceTreeView> view;
        std::shared_ptr<ui::Popup> menu;
        std::optional<unique_id> menuButtonId;

        void toggleMenu(
            const ui::Button &button,
            bool sort);
        void closeMenu();
    };
}
