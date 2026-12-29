export module etabli.app.desktop_window;

import etabli.geometry_2d;
import etabli.ui.core;

export namespace etabli {
    class DesktopWindow : public ui::Window {
    public:
        DesktopWindow(const Rect &rect);
    };
}
