export module etabli.app.default_application_window;

import std;
import etabli.app.file_operations;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.ui.panel;
import etabli.ui.text_edit;
import etabli.ui.tree_view;
import etabli.window_event;

export namespace etabli {
    class DefaultApplicationWindow final : public SettingsWindow {
    public:
        DefaultApplicationWindow(
            std::string filename,
            FileAssociations associations,
            Rect workspace,
            const theme::Theme &appearance,
            const WindowStateStore &windowStates,
            std::optional<WindowState> state);

        static const WindowStateKey STATE_KEY;

        void onAttach() override;
        bool onKeyDown(KeyCode key) override;

    private:
        const std::string filename;
        FileAssociations associations;
        const WindowStateStore &windowStates;
        std::shared_ptr<ui::TreeView> tree;
        std::shared_ptr<ui::Panel> currentApplication;
        std::shared_ptr<ui::TextEdit> customCommand;

        void createCustomCommandSection();
        void showDefaultApplication(
            std::string label,
            FileApplicationIcon icon);
        void populateApplicationRow(
            ui::Panel &row,
            const std::string &label,
            const FileApplicationIcon &icon);
        bool activateItem(const std::shared_ptr<ui::TreeView::Item> &item);
        void runAction(const std::function<void()> &action);
        void saveState() const;
    };
}
