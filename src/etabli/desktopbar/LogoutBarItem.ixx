export module etabli.app.logout_bar_item;

import etabli.app.session_actions;
import etabli.app.theme;
import etabli.ui.core;

export namespace etabli {
    class LogoutBarItem : public ui::Widget {
    public:
        LogoutBarItem(
            const theme::Theme &appearance,
            SessionActionSelection actions);

    protected:
        void onAttach() override;
        void eventAspectRatioChanged() override;

    private:
        const theme::Theme &appearance;
        SessionActionSelection actions;

        void resizeIcons();
    };
}
