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

export module etabli.edit.sources.completion_popup;

import std;
import etabli.ui;
import etabli.edit.sources.lsp_types;

export namespace etabli::edit {

    class CompletionPopup : public etabli::ui::Popup {
    public:
        using Popup::Popup;

        void showItems(float width,
                       float lineHeight,
                       float fontScale,
                       const std::vector<CompletionItem> &items);

        void moveSelection(int delta) const;

        std::optional<CompletionItem> takeSelectedItem();

    private:
        float lineHeight{0.0f};
        std::vector<CompletionItem> items;
        std::shared_ptr<etabli::ui::ListBox> list;
    };

}
