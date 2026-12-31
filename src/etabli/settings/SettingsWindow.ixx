export module etabli.app.settings_window;

import std;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.form_window;

export namespace etabli {
    class SettingsWindow : public ui::FormWindow {
    protected:
        const theme::Theme &appearance;

        SettingsWindow(
            std::string title,
            Rect workspace,
            Rect rect,
            float minimumHeight,
            const theme::Theme &appearance);
    };
}
