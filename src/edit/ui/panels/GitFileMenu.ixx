export module etabli.edit.ui.panel.git_file_menu;

import std;
import etabli.ui.popup;

export namespace etabli::edit {
    class GitFileMenu : public ui::Popup {
    public:
        GitFileMenu(
            float x,
            float y,
            std::function<void(bool)> choose);
        void eventAttach() override;

    private:
        std::function<void(bool)> choose;
    };
}
