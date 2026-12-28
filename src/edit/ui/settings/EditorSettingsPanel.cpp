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
