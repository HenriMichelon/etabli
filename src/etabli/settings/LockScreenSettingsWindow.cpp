module etabli.app.lock_screen_settings_window;

import etabli.app.idle_settings_window;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.locale;
import etabli.platform.wayland.display_settings;

namespace etabli {
    LockScreenSettingsWindow::LockScreenSettingsWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance)
        : IdleSettingsWindow{
              _T("etabli_lock_screen_settings"),
              workspace,
              rect,
              {{IdleSetting::LockDelay,
                "etabli_idle_lock_delay",
                true}},
              appearance} {}
}
