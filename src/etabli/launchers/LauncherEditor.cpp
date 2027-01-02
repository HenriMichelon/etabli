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

module etabli.app.launcher_editor;

import std;
import etabli.app.desktop_shortcut;
import etabli.app.file_operations;
import etabli.app.launcher_file;
import etabli.app.preferences;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.ui.confirm_dialog;
import etabli.ui.core;
import etabli.ui.modal_dialog;
import etabli.ui.button;
import etabli.ui.event;
import etabli.ui.icon;
import etabli.ui.icon_svg;
import etabli.utils;
import etabli.ui.alignment;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.dialog;
import etabli.ui.floating_window;
import etabli.ui.form_window;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.window_event;

namespace etabli {
    LauncherEditor::LauncherEditor(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance,
        LauncherFields fields,
        std::function<bool(const LauncherFields &)> save,
        std::function<void(std::shared_ptr<NativeWindow>)> registerChooserWindow)
        : SettingsWindow{
              _T("etabli_launcher_editor"),
              workspace,
              rect,
              appearance.getLauncherEditorMinimumHeight(),
              appearance},
          fields{std::move(fields)},
          save{std::move(save)},
          registerChooserWindow{std::move(registerChooserWindow)} {}

    void LauncherEditor::onAttach() {
        SettingsWindow::onAttach();
        name = addField("etabli_launcher_name", fields.name);
        if (fields.kind != LauncherKind::INTERNET_SHORTCUT) {
            comment = addField("etabli_launcher_comment", fields.comment);
        }
        const bool command = fields.kind == LauncherKind::APPLICATION || fields.kind == LauncherKind::WINDOWS_LINK;
        target = addField(
            command ? "etabli_launcher_command" : "etabli_launcher_target",
            fields.target,
            fields.kind != LauncherKind::INTERNET_SHORTCUT,
            fields.kind == LauncherKind::LINK);
        if (fields.kind == LauncherKind::WINDOWS_LINK) {
            arguments = addField("etabli_launcher_arguments", fields.arguments);
        }
        if (command) {
            directory = addField("etabli_launcher_directory", fields.directory, false, true);
        }
        icon = addField("etabli_launcher_icon", fields.icon, true);

#ifndef _WIN32
        if (fields.kind == LauncherKind::APPLICATION) {
            startup = addOption("etabli_launcher_startup", fields.startupNotification);
            terminal = addOption("etabli_launcher_terminal", fields.terminal);
        }
#endif
        auto actions = createFormRow(appearance.getSettingsFieldHeight(), ui::Alignment::BOTTOM);
        createFormButton(*actions, appearance.getLauncherEditorButtonWidth(), _T("etabli_launcher_save"), [this] {
            saveFields();
        });
        name->setFocus();
    }

    std::shared_ptr<ui::TextEdit> LauncherEditor::addField(
        const char *label,
        const std::string &value,
        bool browseFile,
        bool browseDirectory) {
        const auto row = createLabeledFormRow(
            appearance.getSettingsFieldHeight(),
            appearance.getLauncherEditorLabelWidth(),
            _T(label));
        const auto field = std::make_shared<ui::TextEdit>();
        const auto addBrowseButton = [&](bool folder) {
            const auto button = row->create<ui::Button>(
                appearance.getDirectoryButtonResource(),
                ui::Alignment::RIGHTCENTER);
            const auto iconPath = appearance.iconPath(folder ? "etabli-folder.svg" : "etabli-file.svg");
            const auto glyph = button->create<ui::IconSVG>(
                appearance.getQuitIconResource(),
                ui::Alignment::CENTER,
                iconPath.string(),
                0.0f);
            glyph->setScale(appearance.getIconScale());
            subscribe(ui::UIEvent::OnClick, button->id, [this, field, folder](const auto &) {
                choosePath(field, folder);
            });
        };
        if (browseDirectory) {
            addBrowseButton(true);
        }
        if (browseFile) {
            addBrowseButton(false);
        }
        row->add(field, ui::Alignment::FILL);
        field->setText(value);
        return field;
    }

    std::shared_ptr<ui::CheckBox> LauncherEditor::addOption(
        const char *label,
        bool checked) {
        const auto row = createLabeledFormRow(
            appearance.getSettingsFieldHeight(),
            appearance.getLauncherEditorLabelWidth(),
            {});
        const auto option = row->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
        option->setState(checked ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
        row->create<ui::Text>(ui::Alignment::LEFTCENTER, _T(label));
        return option;
    }

    void LauncherEditor::onDetach() {
        if (const auto cancel = std::exchange(cancelChooser, {})) {
            cancel();
        }
        SettingsWindow::onDetach();
    }

    void LauncherEditor::choosePath(
        const std::shared_ptr<ui::TextEdit> &field,
        bool folder) {
        if (const auto cancel = std::exchange(cancelChooser, {})) {
            cancel();
        }
        const ui::OpenFileDialogOptions options{
            .mode = ui::OpenFileDialogMode::INTEGRATED,
            .iconThemeId = appearance.getIconThemeId(),
            .cursorThemeId = appearance.getCursorThemeId(),
            .viewPreferences = EtabliPreferences{}.getFileChooserStore(),
            .openOnDoubleClick = [] { return false; },
            .registerDetachedWindow = registerChooserWindow};
        const auto callback = [owner = weak_from_this(), field](const std::string &path) {
            const auto window = owner.lock();
            if (!window || window->isClosing() || path.empty()) {
                return;
            }
            const auto &editor = static_cast<const LauncherEditor &>(*window);
            if (field == editor.target && editor.fields.kind == LauncherKind::LINK) {
                field->setText(makePathShortcut(std::filesystem::u8path(path)).url);
                return;
            }
            if (field == editor.target && editor.fields.kind == LauncherKind::APPLICATION) {
                std::string command{"\""};
                for (const char character : path) {
#ifndef _WIN32
                    if (character == '%') {
                        command += '%';
                    }
                    if (std::string_view{"\"\\$\x60"}.contains(character)) {
                        command += '\\';
                    }
#endif
                    command += character;
                }
                field->setText(command + '"');
                return;
            }
            field->setText(path);
        };
        const auto title = _T(
            folder          ? "file_chooser_folder"
            : field == icon ? "etabli_launcher_icon"
                            : "file_chooser_open");
        try {
            if (folder) {
                const auto location = field == target && field->getText().starts_with("file://")
                                          ? fileDisplayName(shortcutFilePath(field->getText()))
                                          : field->getText();
                cancelChooser = ui::OpenFileDialog::openDirectory(*this, options, callback, location, title);
            } else {
                const auto filters =
                    field == icon
                        ? std::vector<
                              ui::OpenFileDialog::
                                  Filter>{{_T("etabli_launcher_icon"), fields.kind == LauncherKind::WINDOWS_LINK || fields.kind == LauncherKind::INTERNET_SHORTCUT ? "ico;exe;dll;png;svg" : "png;svg"}}
                        : std::vector<ui::OpenFileDialog::Filter>{};
                cancelChooser = ui::OpenFileDialog::openFile(*this, options, callback, filters, {}, title);
            }
        } catch (const std::exception &error) {
            Log::warning(title, " ", error.what());
            const auto dialog = std::make_shared<ui::ConfirmDialog>(
                title,
                error.what(),
                std::vector<std::string>{_T("etabli_logout_close")});
            dialog->setOnClose([weak = std::weak_ptr{dialog}](auto) {
                if (const auto confirmation = weak.lock()) {
                    confirmation->close();
                }
            });
            dialog->add(*this);
            dialog->show();
        }
    }

    LauncherFields LauncherEditor::getFields() const {
        auto updated = fields;
        updated.name = name->getText();
        updated.target = target->getText();
        updated.icon = icon->getText();
        if (updated.icon != fields.icon) {
            updated.iconIndex = 0;
        }
        if (comment) {
            updated.comment = comment->getText();
        }
        if (arguments) {
            updated.arguments = arguments->getText();
        }
        if (directory) {
            updated.directory = directory->getText();
        }
        if (startup) {
            updated.startupNotification = startup->getState() == ui::CheckWidget::CHECK;
            updated.terminal = terminal->getState() == ui::CheckWidget::CHECK;
        }
        return updated;
    }

    void LauncherEditor::saveFields() {
        if (save(getFields())) {
            requestClose();
        }
    }

    bool LauncherEditor::onKeyDown(KeyCode key) {
        if (key == KeyCode::escape) {
            requestClose();
            return true;
        }
        return SettingsWindow::onKeyDown(key);
    }
}
