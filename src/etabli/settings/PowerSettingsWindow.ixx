export module etabli.app.power_settings_window;

import etabli.app.idle_settings_window;
import etabli.app.theme;
import etabli.geometry_2d;

export namespace etabli {
    class PowerSettingsWindow : public IdleSettingsWindow {
    public:
        PowerSettingsWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance);
    };
}
