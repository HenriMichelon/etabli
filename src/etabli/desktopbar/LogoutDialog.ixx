export module etabli.app.logout_dialog;

import std;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.ui.desktop_icon;
import etabli.ui.modal_dialog;
import etabli.ui.text;
import etabli.window_event;

export namespace etabli {
    class LogoutDialog : public ui::ModalDialog {
    public:
        LogoutDialog(const theme::Theme &appearance);

        std::optional<int> setActions(
            std::vector<SessionAction> actions,
            bool nativePopup);
        void setBusy();
        void showError(const std::string &details);

        void _eventAttach() override;

    protected:
        bool onKeyDown(KeyCode key) override;

    private:
        const theme::Theme &appearance;
        bool busy{};
        std::vector<std::shared_ptr<ui::DesktopIcon>> buttons;
        std::shared_ptr<ui::Text> status;

        void requestClose();
    };
}
