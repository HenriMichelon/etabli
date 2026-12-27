module etabli.edit.ui.settings.appearance;
import std;
import etabli.edit.preferences;
import etabli.edit.ui.theme;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.drop_down_list;
namespace etabli::edit {
    void AppearanceSettingsPage::onAttach() {
        create<ui::Text>(ui::Alignment::TOP, _T("settings_theme"));
        const auto theme = Preferences{}.getEditorTheme();
        const auto field = create<ui::DropDownList>(
            "height=" + std::to_string(Theme::SETTINGS_FIELD_HEIGHT),
            ui::Alignment::TOP,
            std::vector<std::string>{_T("settings_theme_default"), "Windows 95-like", "Ardoise 3D"},
            theme == "slate3d" ? 2 : (theme == "windows95" ? 1 : 0));
        create<ui::Text>(ui::Alignment::TOP, _T("settings_restart"));
        subscribe(ui::UIEvent::OnSelectItem, field->id, [](const auto &event) {
            Preferences{}.setEditorTheme(
                event.payload.index == 2 ? "slate3d" : (event.payload.index == 1 ? "windows95" : "default"));
        });
    }
}
