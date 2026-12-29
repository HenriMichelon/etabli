export module etabli.app.desktop_window;

import etabli.geometry_2d;
import etabli.ui.core;
import etabli.window_event;

export namespace etabli {
    class DesktopWindow : public ui::Window {
    public:
        DesktopWindow(const Rect &rect);

    private:
        bool onShortcutKey(const Key &key) override;
    };
}
