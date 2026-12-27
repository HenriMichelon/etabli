module etabli.edit.ui.settings.fonts;
import std;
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
        const std::array fields{
            std::pair{"interface", "settings_font_interface"},
            std::pair{"terminal", "settings_font_terminal"}};
        for (const auto &[key, label] : fields) {
            create<ui::Text>(ui::Alignment::TOP, _T(label));
            const auto fallback = std::string_view{key} == "terminal" ? Theme{}.TERMINAL_FONT_SCALE : getFontScale();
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
            });
        }
        create<ui::Text>(ui::Alignment::TOP, _T("settings_restart"));
    }
}
