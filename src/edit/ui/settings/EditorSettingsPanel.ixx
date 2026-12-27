export module etabli.edit.ui.settings.editor;
import etabli.edit.ui.settings.panel;
export namespace etabli::edit {
    class EditorSettingsPanel : public SettingsPanel {
    public:
        EditorSettingsPanel();

    protected:
        void addCategories() override;
    };
}
