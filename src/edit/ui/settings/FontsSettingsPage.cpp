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

module etabli.edit.ui.settings.fonts;
import std;
import etabli.context;
import etabli.edit.events;
import etabli.event_manager;
import etabli.edit.preferences;
import etabli.edit.ui.theme;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.spin_box;
import etabli.ui.number_edit;
namespace etabli::edit {
    void FontsSettingsPage::onAttach() {
        struct FontScaleField {
            const char *key;
            const char *label;
            float fallback;
        };
        const auto theme = Theme::load();
        const std::array fields{
            FontScaleField{"interface", "settings_font_interface", theme.INTERFACE_FONT_SCALE},
            FontScaleField{"terminal", "settings_font_terminal", theme.TERMINAL_FONT_SCALE},
            FontScaleField{"mainPanel", "settings_font_main_panel", theme.MAIN_PANEL_FONT_SCALE},
            FontScaleField{"sourceEditor", "settings_font_source_editor", theme.SOURCE_FONT_SCALE}};
        for (const auto &[key, label, fallback] : fields) {
            create<ui::Text>(ui::Alignment::TOP, _T(label));
            const auto spin = create<ui::SpinBox>(
                "height=" + std::to_string(Theme::SETTINGS_FIELD_HEIGHT),
                ui::Alignment::TOP,
                ui::SpinBox::NumberMode::DECIMAL,
                Preferences{}.getFontScale(key, fallback));
            spin->setDecimalPlaces(2);
            const auto field = spin->getNumberEdit();
            subscribe(ui::UIEvent::OnNumberChange, field->id, [key, field, fallback](const auto &event) {
                Preferences{}.setFontScale(key, event.payload.value);
                const auto saved = Preferences{}.getFontScale(key, fallback);
                if (saved != event.payload.value) {
                    field->setValue(saved);
                }
                ctx().events.push(APPEARANCE_CHANGED, Theme::load());
            });
        }
    }
}
