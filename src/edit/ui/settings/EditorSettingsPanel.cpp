module etabli.edit.ui.settings.editor;
import std;
import etabli.locale;
import etabli.edit.ui.settings.panel;
import etabli.edit.ui.settings.appearance;
import etabli.edit.ui.settings.fonts;
namespace etabli::edit {
    EditorSettingsPanel::EditorSettingsPanel() : SettingsPanel{_T("settings_editor_title")} {}
    void EditorSettingsPanel::addCategories() {
        const auto appearance = addCategory(_T("settings_appearance"), std::make_shared<AppearanceSettingsPage>());
        addCategory(_T("settings_fonts"), std::make_shared<FontsSettingsPage>(), appearance);
    }
}
