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

export module etabli.edit.ui.menu.symbol_filter;

import std;
import etabli.edit.ui.source_tree_view;
import etabli.ui.popup;

export namespace etabli::edit {
    class SymbolFilterMenu : public ui::Popup {
    public:
        SymbolFilterMenu(
            float x,
            float y,
            const std::shared_ptr<SourceTreeView> &view);
        void eventAttach() override;

    private:
        std::weak_ptr<SourceTreeView> view;
    };
}
