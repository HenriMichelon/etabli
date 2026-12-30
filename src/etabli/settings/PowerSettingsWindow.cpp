module etabli.app.power_settings_window;

import etabli.app.idle_settings_window;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.locale;
import etabli.platform.wayland.display_settings;

namespace etabli {
    PowerSettingsWindow::PowerSettingsWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance)
        : IdleSettingsWindow{
              _T("etabli_power_settings"),
              workspace,
              rect,
              {{IdleSetting::OutputDelay,
                "etabli_idle_output_delay",
                true},
               {IdleSetting::LidLock,
                "etabli_idle_lid_lock",
                false},
               {IdleSetting::LidOutputOff,
                "etabli_idle_lid_output_off",
                false}},
              appearance} {}
}
