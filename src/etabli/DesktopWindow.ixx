export module etabli.app.desktop_window;

import std;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.window_event;

export namespace etabli {
    class DesktopWindow : public ui::Window {
    public:
        DesktopWindow(const Rect &rect);
        bool shouldFocusFirstWidgetOnRestore() const override { return false; }
        void addNavigationIcon(const std::shared_ptr<ui::DesktopIcon> &icon);

    private:
        std::vector<std::weak_ptr<ui::DesktopIcon>> navigationIcons;

        void onPointerClick(
            float x,
            float y) override;
        bool onShortcutKey(const Key &key) override;
    };
}
