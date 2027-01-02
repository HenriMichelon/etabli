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

module etabli.edit.ui.settings.editor;
import std;
import etabli.locale;
import etabli.edit.keymap;
import etabli.edit.ui.settings.keymap;
import etabli.edit.ui.settings.panel;
import etabli.edit.ui.settings.appearance;
import etabli.edit.ui.settings.fonts;
namespace etabli::edit {
    EditorSettingsPanel::EditorSettingsPanel(KeymapManager &keymap)
        : SettingsPanel{_T("settings_editor_title")},
          keymap{keymap} {}
    void EditorSettingsPanel::addCategories() {
        const auto appearance = addCategory(_T("settings_appearance"), std::make_shared<AppearanceSettingsPage>());
        addCategory(_T("settings_fonts"), std::make_shared<FontsSettingsPage>(), appearance);
        addCategory(_T("settings_keymap"), std::make_shared<KeymapSettingsPage>(keymap));
    }
}
