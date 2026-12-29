export module etabli.app.settings_window;

import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.floating_window;

export namespace etabli {
    class SettingsWindow : public ui::FloatingWindow {
    public:
        SettingsWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance);
        void onAttach() override;

    private:
        const theme::Theme &appearance;
    };
}
