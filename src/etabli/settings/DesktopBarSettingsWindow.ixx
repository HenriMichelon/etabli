export module etabli.app.desktop_bar_settings_window;

import std;
import etabli.app.desktop_bar_item;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.text;

export namespace etabli {
    class DesktopBarSettingsWindow : public SettingsWindow {
    public:
        DesktopBarSettingsWindow(
            Rect workspace,
            Rect rect,
            DesktopBarConfiguration configuration,
            const theme::Theme &appearance);

        DesktopBarConfiguration getConfiguration() const { return configuration; }

    protected:
        void onAttach() override;

    private:
        DesktopBarConfiguration configuration;
        std::array<std::shared_ptr<ui::CheckBox>, DesktopBarConfiguration::itemCount> checks;
        std::array<std::shared_ptr<ui::Text>, DesktopBarConfiguration::itemCount> labels;

        std::array<std::shared_ptr<ui::Button>, DesktopBarConfiguration::itemCount> settingsButtons;

        void updateRows();
        void publishConfiguration();
    };
}
