export module etabli.ui.desktop_icon;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.resources.unique;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.icon_image;
import etabli.ui.icon_svg;
import etabli.ui.text;
import etabli.window_event;

export namespace etabli::ui {
    class DesktopIcon final : public Box {
    public:
        inline static const Event<> ACTIVATED;

        DesktopIcon() {
            allowFocus = true;
            consumeMouseEvent = true;
            setDrawBackground(false);
        }

        void setContent(
            const std::string &label,
            const std::string &iconPath,
            const std::string &iconResource = {}) {
            if (iconPath.ends_with(".png")) {
                create<IconImage>(iconResource, Alignment::TOPCENTER, iconPath);
            } else {
                create<IconSVG>(iconResource, Alignment::TOPCENTER, iconPath, 0.0f);
            }
            create<Text>(Alignment::TOPCENTER, label);
        }

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override {
            if (button != MouseButton::left) {
                return false;
            }
            return Box::eventMouseDown(button, x, y);
        }

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override {
            if (button != MouseButton::left || !isPushed()) {
                return false;
            }
            const auto inside = getRect().contains(x, y);
            Box::eventMouseUp(button, x, y);
            setPushed(false);
            if (!inside) {
                lastClick.reset();
                return false;
            }
            const auto now = std::chrono::steady_clock::now();
            if (lastClick && now - *lastClick <= DOUBLE_CLICK_INTERVAL) {
                lastClick.reset();
                activate();
            } else {
                lastClick = now;
            }
            return true;
        }

        bool onKeyDown(KeyCode key) override {
            if (key != KeyCode::enter) {
                return false;
            }
            lastClick.reset();
            activate();
            return true;
        }

        void onGotFocus() override { setDrawBackground(true); }

        void onLostFocus() override {
            lastClick.reset();
            setDrawBackground(false);
        }

    private:
        static constexpr auto DOUBLE_CLICK_INTERVAL = std::chrono::milliseconds{400};
        std::optional<std::chrono::steady_clock::time_point> lastClick;

        void activate() const { ctx().events.push(ACTIVATED, id); }
    };
}
