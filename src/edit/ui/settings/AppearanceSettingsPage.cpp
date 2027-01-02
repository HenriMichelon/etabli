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

module etabli.edit.ui.settings.appearance;

import std;
import etabli.edit.preferences;
import etabli.edit.ui.theme;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.theme_document;
import etabli.ui.drop_down_list;

namespace etabli::edit {
    void AppearanceSettingsPage::onAttach() {
        create<ui::Text>(ui::Alignment::TOP, _T("settings_theme"));
        auto themes = Theme::availableThemes();
        themes.insert(themes.begin(), ui::ThemeInfo{"default", _T("settings_theme_default")});
        const auto activeTheme = Preferences{}.getEditorTheme();
        const auto selected = std::ranges::find(themes, activeTheme, &ui::ThemeInfo::id);
        std::vector<std::string> names;
        names.reserve(themes.size());
        for (const auto &theme : themes) {
            names.push_back(theme.name);
        }
        const auto field = create<ui::DropDownList>(
            "height=" + std::to_string(Theme::SETTINGS_FIELD_HEIGHT),
            ui::Alignment::TOP,
            std::move(names),
            selected == themes.end() ? 0 : static_cast<int>(selected - themes.begin()));
        create<ui::Text>(ui::Alignment::TOP, _T("settings_restart"));
        subscribe(ui::UIEvent::OnSelectItem, field->id, [themes = std::move(themes)](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (index < themes.size()) {
                Preferences{}.setEditorTheme(themes[index].id);
            }
        });
    }
}
