export module etabli.app.etabli_settings_window;

import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;

export namespace etabli {
    class EtabliSettingsWindow : public SettingsWindow {
    public:
        EtabliSettingsWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance);

        void onAttach() override;
    };
}
