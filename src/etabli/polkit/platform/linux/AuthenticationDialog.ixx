export module etabli.app.authentication_dialog;

import std;
import etabli.app.authentication_agent;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.button;
import etabli.ui.drop_down_list;
import etabli.ui.floating_window;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.window_event;

export namespace etabli {
    class AuthenticationDialog : public ui::FloatingWindow {
    public:
        AuthenticationDialog(
            AuthenticationAgent &agent,
            const AuthenticationRequest &request,
            const theme::Theme &appearance,
            Rect workspace);
        void onAttach() override;
        void onDetach() override;
        bool onKeyDown(KeyCode key) override;
        unsigned long getRequestId() const { return view.id; }
        void update(const AuthenticationRequest &request);

    private:
        AuthenticationAgent &agent;
        AuthenticationRequest view;
        const theme::Theme &appearance;
        std::shared_ptr<ui::DropDownList> identities;
        std::shared_ptr<ui::Text> prompt;
        std::shared_ptr<ui::Text> status;
        std::shared_ptr<ui::Text> actionLabel;
        std::shared_ptr<ui::TextEdit> response;
        std::shared_ptr<ui::Button> action;

        void submit();
        void updateControls();
    };
}
