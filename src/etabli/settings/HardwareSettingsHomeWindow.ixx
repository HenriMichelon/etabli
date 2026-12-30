export module etabli.app.hardware_settings_home_window;

import etabli.app.desktop_settings_home_window;
import etabli.app.theme;
import etabli.geometry_2d;

export namespace etabli {
    class HardwareSettingsHomeWindow : public DesktopSettingsHomeWindow {
    public:
        HardwareSettingsHomeWindow(
            Rect workspace,
            Rect rect,
            bool listView,
            float zoom,
            bool showHiddenFiles,
            const theme::Theme &appearance);
    };
}
