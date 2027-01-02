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

export module etabli.edit.ui.settings.panel;
import std;
import etabli.ui.core;
import etabli.ui.modal_dialog;
import etabli.ui.tree_view;
import etabli.window_event;
export namespace etabli::edit {
    class SettingsPanel : public ui::ModalDialog {
    public:
        SettingsPanel(const std::string &title);
        void onAttach() override;

    protected:
        std::shared_ptr<ui::TreeView> categories;
        std::shared_ptr<ui::Widget> pages;
        std::vector<std::pair<std::shared_ptr<ui::TreeView::Item>, std::shared_ptr<ui::Widget>>> entries;
        bool onKeyDown(KeyCode key) override;
        virtual void addCategories() = 0;
        std::shared_ptr<ui::TreeView::Item> addCategory(
            const std::string &label,
            const std::shared_ptr<ui::Widget> &page,
            const std::shared_ptr<ui::TreeView::Item> &parent = {});
    };
}
