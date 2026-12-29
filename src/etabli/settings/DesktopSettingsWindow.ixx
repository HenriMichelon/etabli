export module etabli.app.desktop_settings_window;

import std;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;

export namespace etabli {
    class DesktopSettingsWindow : public SettingsWindow {
    public:
        DesktopSettingsWindow(
            Rect workspace,
            Rect rect,
            std::string dateFormat,
            std::string timeFormat,
            const theme::Theme &appearance);

        const std::string &getDateFormat() const { return dateFormat; }
        const std::string &getTimeFormat() const { return timeFormat; }

    protected:
        void onAttach() override;

    private:
        std::string dateFormat;
        std::string timeFormat;
    };
}
