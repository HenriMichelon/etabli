export module etabli.app.desktop_bar;

import std;
import etabli.app.desktop_bar_item;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.ui.box;
import etabli.ui.core;

export namespace etabli {
    class DesktopBar : public ui::Box {
    public:
        DesktopBar(
            const theme::Theme &appearance,
            std::string dateFormat,
            std::string timeFormat,
            DesktopBarConfiguration configuration,
            bool localSession = false);

        void setAvailableSessionActions(SessionActionSelection actions);

    protected:
        void onAttach() override;

    private:
        const theme::Theme &appearance;
        std::string dateFormat;
        std::string timeFormat;
        DesktopBarConfiguration configuration;
        const bool localSession;
        std::optional<SessionActionSelection> availableSessionActions;
        std::vector<std::shared_ptr<ui::Widget>> items;

        void updateItems();
    };
}
