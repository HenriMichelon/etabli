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
        static constexpr std::array themes{"default", "windows95", "slate3d", "slate-material", "default-3d"};
        const auto theme = Preferences{}.getEditorTheme();
        const auto selected = std::find(themes.begin(), themes.end(), theme);
        const auto field = create<ui::DropDownList>(
            "height=" + std::to_string(Theme::SETTINGS_FIELD_HEIGHT),
            ui::Alignment::TOP,
            std::vector<std::string>{
                _T("settings_theme_default"),
                "Windows 95-like",
                "Ardoise 3D",
                "Ardoise Material",
                "Défaut 3D"},
            selected == themes.end() ? 0 : static_cast<int>(selected - themes.begin()));
        create<ui::Text>(ui::Alignment::TOP, _T("settings_restart"));
        subscribe(ui::UIEvent::OnSelectItem, field->id, [](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (index < themes.size()) {
                Preferences{}.setEditorTheme(themes[index]);
            }
        });
    }
}
