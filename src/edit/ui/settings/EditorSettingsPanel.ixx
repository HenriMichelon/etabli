export module etabli.edit.ui.settings.editor;
import etabli.edit.keymap;
import etabli.edit.ui.settings.panel;
export namespace etabli::edit {
    class EditorSettingsPanel : public SettingsPanel {
    public:
        EditorSettingsPanel(KeymapManager &keymap);

    protected:
        void addCategories() override;

    private:
        KeymapManager &keymap;
    };
}
