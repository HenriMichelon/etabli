export module etabli.app.etabli_settings_window;

import etabli.app.settings_window;
import etabli.app.theme;
import etabli.event_manager;
import etabli.geometry_2d;

export namespace etabli {
    class EtabliSettingsWindow : public SettingsWindow {
    public:
        inline static constexpr Event<> OnClearWindowStates{};

        EtabliSettingsWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance);

        void onAttach() override;
    };
}
