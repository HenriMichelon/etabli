export module etabli.ui.desktop_icon;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.types;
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
            redrawOnMouseMove = true;
            setDrawBackground(false);
        }

        void setDefaultKeyboardActivationEnabled(bool enabled) { defaultKeyboardActivationEnabled = enabled; }

        void setHandCursorEnabled(bool enabled) {
            handCursorEnabled = enabled;
            if (!enabled) {
                resetHoverCursor();
            }
        }

        void setContent(
            const std::string &label,
            const std::string &iconPath,
            const std::string &iconResource = {}) {
            if (iconPath.ends_with(".png")) {
                glyph = create<IconImage>(iconResource, Alignment::TOPCENTER, iconPath);
            } else {
                glyph = create<IconSVG>(iconResource, Alignment::TOPCENTER, iconPath, 0.0f);
            }
            create<Text>(Alignment::TOPCENTER, label);
        }

        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override {
            const auto consumed = Box::eventMouseMove(buttonsState, x, y);
            const auto icon = glyph.lock();
            if (handCursorEnabled && isAttached() && isEnabled() && isVisible() && icon &&
                icon->getRect().contains(x, y)) {
                if (!handCursorActive) {
                    getNativeWindow().setMouseCursor(MouseCursor::hand);
                    handCursorActive = true;
                }
            } else {
                resetHoverCursor();
            }
            return consumed;
        }

        void onMouseLeave() override { resetHoverCursor(); }

        void onHide() override { resetHoverCursor(); }

        void onDetach() override { resetHoverCursor(); }

        void onDisable() override { resetHoverCursor(); }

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
                return false;
            }
            activate();
            return true;
        }

        bool onKeyDown(KeyCode key) override {
            if (!defaultKeyboardActivationEnabled || key != KeyCode::enter) {
                return false;
            }
            activate();
            return true;
        }

        void onGotFocus() override { setDrawBackground(true); }

        void onLostFocus() override { setDrawBackground(false); }

    private:
        std::weak_ptr<Widget> glyph;
        bool defaultKeyboardActivationEnabled{true};
        bool handCursorEnabled{true};
        bool handCursorActive{};

        void resetHoverCursor() {
            if (handCursorActive) {
                if (isAttached()) {
                    getNativeWindow().setMouseCursor(MouseCursor::arrow);
                }
                handCursorActive = false;
            }
        }

        void activate() const { ctx().events.push(ACTIVATED, id); }
    };
}
