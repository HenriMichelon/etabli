export module etabli.app.theme_settings_window;

import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;

export namespace etabli {
    class ThemeSettingsWindow : public SettingsWindow {
    public:
        ThemeSettingsWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance);

        void onAttach() override;
    };
}
