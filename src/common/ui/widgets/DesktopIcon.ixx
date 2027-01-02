/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

export module etabli.ui.desktop_icon;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.types;
import etabli.resources.image;
import etabli.resources.unique;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.icon_image;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.window_event;

export namespace etabli::ui {
    class DesktopIcon final : public Box {
    public:
        inline static const Event<> ACTIVATED;
        inline static const Event<Point2D> SECONDARY_ACTIVATED;
        inline static const Event<> POSITION_COMMITTED;

        enum class Presentation { DESKTOP, BUTTON, ICON_ONLY };

        DesktopIcon(
            std::optional<float> dragThreshold = {},
            Presentation presentation = Presentation::DESKTOP)
            : Box{presentation == Presentation::ICON_ONLY ? WIDGET
                  : presentation == Presentation::BUTTON  ? BUTTON
                                                          : BOX},
              dragThreshold{dragThreshold},
              presentation{presentation} {
            allowFocus = true;
            consumeMouseEvent = true;
            redrawOnMouseMove = true;
            redrawOnMouseEvent = presentation == Presentation::BUTTON;
            moveChildrenOnPush = presentation == Presentation::BUTTON;
            setDrawBackground(presentation == Presentation::BUTTON);
        }

        void setDefaultKeyboardActivationEnabled(bool enabled) { defaultKeyboardActivationEnabled = enabled; }

        void setOpenOnDoubleClick(bool enabled) {
            openOnDoubleClick = enabled;
            lastClick.reset();
        }

        void setSecondaryActivationEnabled(bool enabled) { secondaryActivationEnabled = enabled; }

        void setHandCursorEnabled(bool enabled) {
            handCursorEnabled = enabled;
            if (!enabled) {
                resetHoverCursor();
            }
        }

        void setContent(
            const std::string &label,
            const std::string &iconPath,
            const std::string &iconResource = {},
            std::optional<float> labelScale = {},
            float spacing = 0.0f,
            std::shared_ptr<const Image> iconImage = {}) {
            const auto group = presentation == Presentation::BUTTON && !label.empty() ? create<Panel>(Alignment::CENTER)
                                                                                      : nullptr;
            auto &content = group ? static_cast<Widget &>(*group) : static_cast<Widget &>(*this);
            auto alignment = label.empty() ? Alignment::CENTER : Alignment::TOPCENTER;
            if (presentation == Presentation::ICON_ONLY && label.empty() && iconResource.empty()) {
                alignment = Alignment::FILL;
            }
            if (iconImage) {
                this->iconImage = std::move(iconImage);
                glyph = content.create<IconImage>(iconResource, alignment, *this->iconImage);
            } else if (iconPath.ends_with(".png")) {
                glyph = content.create<IconImage>(iconResource, alignment, iconPath);
            } else {
                glyph = content.create<IconSVG>(iconResource, alignment, iconPath, 0.0f);
            }
            if (label.empty()) {
                caption.reset();
                return;
            }

            const auto text = content.create<Text>(group ? Alignment::BOTTOMCENTER : Alignment::TOPCENTER, label);
            caption = text;
            if (labelScale) {
                text->setFontScale(*labelScale);
                const auto availableWidth = getRequestedWidth() - 2 * (getHBorder() + getPadding());
                if (availableWidth > 0.0f && text->getRequestedWidth() > availableWidth) {
                    text->setFontScale(*labelScale * availableWidth / text->getRequestedWidth());
                }
            }
            if (group) {
                group->setDrawBackground(false);
                if (const auto icon = glyph.lock()) {
                    group->setSize(
                        std::max(icon->getRequestedWidth(), text->getRequestedWidth()),
                        icon->getRequestedHeight() + spacing + text->getRequestedHeight());
                }
            }
        }

        bool matchesContent(auto matches) const {
            for (const auto *part : {&glyph, &caption}) {
                if (const auto widget = part->lock(); widget && widget->isVisible()) {
                    const auto &bounds = widget->getRect();
                    if (bounds.width > 0.0f && bounds.height > 0.0f && matches(bounds)) {
                        return true;
                    }
                }
            }
            return false;
        }

        void setGlyphImage(
            std::shared_ptr<const Image> image,
            const std::string &resource) {
            const auto previous = glyph.lock();
            if (!previous || !image) {
                return;
            }
            auto &parent = *previous->getParent();
            glyph = parent.addAfter(std::make_shared<IconImage>(*image), previous, previous->getAlignment(), resource);
            parent.remove(previous);
            iconImage = std::move(image);
        }

        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override {
            Box::eventMouseMove(buttonsState, x, y);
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
            return false;
        }

        void onAttach() override {
            if (!dragThreshold) {
                return;
            }
            const auto nativeId = getNativeWindow().id;
            subscribe(UIEvent::OnMouseMove, nativeId, [this](const auto &event) {
                if ((event.payload.buttonsState & static_cast<uint32>(MouseButton::left)) != 0) {
                    updateDrag(event.payload.x, event.payload.y);
                } else {
                    finishDrag();
                }
            });
            subscribe(UIEvent::OnMouseUp, nativeId, [this](const auto &event) {
                if (!press || event.payload.button != MouseButton::left) {
                    return;
                }
                updateDrag(event.payload.x, event.payload.y);
                const auto click = !dragging && getScreenRect().contains(event.payload.x, event.payload.y);
                finishDrag();
                if (click) {
                    activateFromClick();
                } else {
                    lastClick.reset();
                }
            });
        }

        void onMouseLeave() override {
            secondaryPressed = false;
            resetHoverCursor();
        }

        void onHide() override {
            lastClick.reset();
            secondaryPressed = false;
            finishDrag();
            resetHoverCursor();
        }

        void onDetach() override {
            lastClick.reset();
            secondaryPressed = false;
            finishDrag();
            resetHoverCursor();
        }

        void onDisable() override {
            lastClick.reset();
            secondaryPressed = false;
            finishDrag();
            resetHoverCursor();
        }

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override {
            if (button == MouseButton::right) {
                lastClick.reset();
            }
            if (secondaryActivationEnabled && button == MouseButton::right) {
                secondaryPressed = isEnabled() && isVisible() && getRect().contains(x, y);
                return secondaryPressed;
            }
            if (button != MouseButton::left) {
                return false;
            }
            const auto consumed = Box::eventMouseDown(button, x, y);
            if (consumed && dragThreshold) {
                const auto rect = getRect();
                const auto screen = getScreenRect();
                press = Point2D{x + screen.x - rect.x, y + screen.y - rect.y};
                initialPosition = {rect.x, rect.y};
            }
            return consumed;
        }

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override {
            if (secondaryActivationEnabled && button == MouseButton::right) {
                const auto pressed = std::exchange(secondaryPressed, false);
                if (!pressed || !isEnabled() || !isVisible() || !getRect().contains(x, y)) {
                    return false;
                }
                ctx().events.push(SECONDARY_ACTIVATED, {x, y}, id);
                return true;
            }
            if (button != MouseButton::left || !isPushed()) {
                return false;
            }
            const auto inside = getRect().contains(x, y);
            Box::eventMouseUp(button, x, y);
            setPushed(false);
            if (press) {
                return true;
            }
            if (!inside) {
                lastClick.reset();
                return false;
            }
            activateFromClick();
            return true;
        }

        bool onKeyDown(KeyCode key) override {
            if (!defaultKeyboardActivationEnabled || key != KeyCode::enter) {
                return false;
            }
            activate();
            return true;
        }

        void onGotFocus() override { setDrawBackground(presentation != Presentation::ICON_ONLY); }

        void onLostFocus() override {
            lastClick.reset();
            finishDrag();
            setDrawBackground(presentation == Presentation::BUTTON);
        }

    private:
        std::shared_ptr<const Image> iconImage;
        std::weak_ptr<Widget> glyph;
        std::weak_ptr<Widget> caption;
        std::optional<float> dragThreshold;
        Presentation presentation;
        std::optional<Point2D> press;
        Point2D initialPosition{};
        bool dragging{};
        bool openOnDoubleClick{};
        std::optional<std::chrono::steady_clock::time_point> lastClick;
        bool defaultKeyboardActivationEnabled{true};
        bool secondaryActivationEnabled{};
        bool secondaryPressed{};
        bool handCursorEnabled{true};
        bool handCursorActive{};

        void updateDrag(
            float x,
            float y) {
            if (!press || !getParent()) {
                return;
            }
            const auto dx = x - press->x;
            const auto dy = y - press->y;
            if (!dragging && std::hypot(dx, dy) <= *dragThreshold) {
                return;
            }

            lastClick.reset();
            dragging = true;
            const auto &area = getParent()->getRect();
            const auto &rect = getRect();
            setPos(
                std::clamp(initialPosition.x + dx, area.x, area.x + std::max(0.0f, area.width - rect.width)),
                std::clamp(initialPosition.y + dy, area.y, area.y + std::max(0.0f, area.height - rect.height)));
        }

        void finishDrag() {
            if (!press) {
                return;
            }
            press.reset();
            setPushed(false);
            if (dragging) {
                dragging = false;
                const auto &rect = getRect();
                if (rect.x != initialPosition.x || rect.y != initialPosition.y) {
                    ctx().events.push(POSITION_COMMITTED, id);
                }
            }
        }

        void resetHoverCursor() {
            if (handCursorActive) {
                if (isAttached()) {
                    getNativeWindow().setMouseCursor(MouseCursor::arrow);
                }
                handCursorActive = false;
            }
        }

        void activateFromClick() {
            if (openOnDoubleClick) {
                constexpr auto doubleClickInterval = std::chrono::milliseconds{400};
                const auto now = std::chrono::steady_clock::now();
                if (!lastClick || now - *lastClick > doubleClickInterval) {
                    lastClick = now;
                    return;
                }
                lastClick.reset();
            }
            activate();
        }

        void activate() const { ctx().events.push(ACTIVATED, id); }
    };
}
