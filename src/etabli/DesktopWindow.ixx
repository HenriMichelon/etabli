export module etabli.app.desktop_window;

import std;
import etabli.web_link;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.window_event;

export namespace etabli {
    class DesktopWindow : public ui::Window {
    public:
        DesktopWindow(const Rect &rect);
        bool shouldFocusFirstWidgetOnRestore() const override { return false; }
        void setShortcutDropArea(std::function<Rect()> area) { shortcutDropArea = std::move(area); }
        void addNavigationIcon(const std::shared_ptr<ui::DesktopIcon> &icon);

    private:
        std::vector<std::weak_ptr<ui::DesktopIcon>> navigationIcons;
        std::function<Rect()> shortcutDropArea;

        bool acceptsShortcutDrop(
            float x,
            float y) const;
        bool dropWebLink(
            const WebLink *link,
            float x,
            float y) override;
        bool dropFiles(
            const std::vector<std::filesystem::path> &paths,
            float x,
            float y,
            bool copy,
            bool perform) override;
        bool dropPayload(
            const std::any &payload,
            float x,
            float y,
            bool perform) override;
        std::optional<MouseCursor> getAcceptedDropCursor() const override { return MouseCursor::dragShortcut; }
        bool onMouseUp(
            MouseButton button,
            float x,
            float y) override;
        void onPointerClick(
            float x,
            float y) override;
        bool onShortcutKey(const Key &key) override;
    };
}
