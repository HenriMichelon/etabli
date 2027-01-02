export module etabli.app.logout_dialog;

import std;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.desktop_icon;
import etabli.ui.modal_dialog;
import etabli.window_event;

export namespace etabli {
    class LogoutDialog : public ui::ModalDialog {
    public:
        LogoutDialog(
            const theme::Theme &appearance,
            std::optional<Rect> anchor);

        void setActions(const std::vector<SessionAction> &actions);
        theme::Size measureActions() const;
        void placeActions(theme::Size size);
        void showActions();
        void setBusy();

        void _eventAttach() override;

    protected:
        bool onKeyDown(KeyCode key) override;

    private:
        struct Entry {
            std::optional<SessionAction> action;
            const char *label;
            const char *icon;
        };

        static constexpr std::size_t columnCount = 3;
        const theme::Theme &appearance;
        const std::optional<Rect> anchor;
        bool busy{};
        std::vector<Entry> entries;
        std::vector<std::shared_ptr<ui::DesktopIcon>> buttons;

        float getActionRowWidth(
            std::size_t count,
            float aspect) const;
        float getActionRowHeight(float aspect) const;
        float getActionGridHeight(float aspect) const;
        void requestClose();
    };
}
