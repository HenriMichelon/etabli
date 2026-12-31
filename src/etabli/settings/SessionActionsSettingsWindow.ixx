export module etabli.app.session_actions_settings_window;

import etabli.app.session_actions;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;

export namespace etabli {
    class SessionActionsSettingsWindow : public SettingsWindow {
    public:
        SessionActionsSettingsWindow(
            Rect workspace,
            Rect rect,
            SessionActionSelection actions,
            bool saveExternalSession,
            const theme::Theme &appearance);

        SessionActionSelection getActions() const { return actions; }
        bool savesExternalSession() const { return saveExternalSession; }

    protected:
        void onAttach() override;

    private:
        SessionActionSelection actions;
        bool saveExternalSession;
    };
}
