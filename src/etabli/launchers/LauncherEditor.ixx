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

export module etabli.app.launcher_editor;

import std;
import etabli.app.launcher_file;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.ui.check_box;
import etabli.ui.dialog;
import etabli.ui.text_edit;
import etabli.window_event;

export namespace etabli {
    class LauncherEditor : public SettingsWindow {
    public:
        LauncherEditor(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance,
            LauncherFields fields,
            std::function<bool(const LauncherFields &)> save,
            std::function<void(std::shared_ptr<NativeWindow>)> registerChooserWindow);
        void onAttach() override;
        void onDetach() override;
        LauncherFields getFields() const;

    private:
        LauncherFields fields;
        std::function<bool(const LauncherFields &)> save;
        std::function<void(std::shared_ptr<NativeWindow>)> registerChooserWindow;
        ui::OpenFileDialog::Cancel cancelChooser;
        std::shared_ptr<ui::TextEdit> name;
        std::shared_ptr<ui::TextEdit> comment;
        std::shared_ptr<ui::TextEdit> target;
        std::shared_ptr<ui::TextEdit> arguments;
        std::shared_ptr<ui::TextEdit> directory;
        std::shared_ptr<ui::TextEdit> icon;
        std::shared_ptr<ui::CheckBox> startup;
        std::shared_ptr<ui::CheckBox> terminal;

        std::shared_ptr<ui::TextEdit> addField(
            const char *label,
            const std::string &value,
            bool browseFile = false,
            bool browseDirectory = false);
        std::shared_ptr<ui::CheckBox> addOption(
            const char *label,
            bool checked);
        void choosePath(
            const std::shared_ptr<ui::TextEdit> &field,
            bool folder);
        void saveFields();
        bool onKeyDown(KeyCode key) override;
    };
}
