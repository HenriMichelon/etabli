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

export module etabli.app.default_application_window;

import std;
import etabli.app.file_operations;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.ui.panel;
import etabli.ui.text_edit;
import etabli.ui.tree_view;
import etabli.window_event;

export namespace etabli {
    class DefaultApplicationWindow final : public SettingsWindow {
    public:
        DefaultApplicationWindow(
            std::string filename,
            FileAssociations associations,
            Rect workspace,
            const theme::Theme &appearance,
            const WindowStateStore &windowStates,
            std::optional<WindowState> state);

        static const WindowStateKey STATE_KEY;

        void onAttach() override;
        bool onKeyDown(KeyCode key) override;

    private:
        const std::string filename;
        FileAssociations associations;
        const WindowStateStore &windowStates;
        std::shared_ptr<ui::TreeView> tree;
        std::shared_ptr<ui::Panel> currentApplication;
        std::shared_ptr<ui::TextEdit> customCommand;

        void createCustomCommandSection();
        void showDefaultApplication(
            std::string label,
            FileApplicationIcon icon);
        void populateApplicationRow(
            ui::Panel &row,
            const std::string &label,
            const FileApplicationIcon &icon);
        bool activateItem(const std::shared_ptr<ui::TreeView::Item> &item);
        void runAction(const std::function<void()> &action);
        void saveState() const;
    };
}
