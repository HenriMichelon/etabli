export module etabli.app.lock_screen_settings_window;

import etabli.app.idle_settings_window;
import etabli.app.theme;
import etabli.geometry_2d;

export namespace etabli {
    class LockScreenSettingsWindow : public IdleSettingsWindow {
    public:
        LockScreenSettingsWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance);
    };
}
