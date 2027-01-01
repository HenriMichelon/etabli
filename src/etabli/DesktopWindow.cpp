module etabli.app.desktop_window;

import std;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.window_event;

namespace etabli {
    DesktopWindow::DesktopWindow(const Rect &rect) : ui::Window{rect} {}

    void DesktopWindow::addNavigationIcon(const std::shared_ptr<ui::DesktopIcon> &icon) {
        std::erase_if(navigationIcons, [](const auto &candidate) { return candidate.expired(); });
        navigationIcons.push_back(icon);
    }

    void DesktopWindow::onPointerClick(
        float x,
        float y) {
        const auto hitIcon = std::ranges::any_of(navigationIcons, [x, y](const auto &candidate) {
            const auto icon = candidate.lock();
            return icon && icon->isVisible() && icon->isEnabled() && icon->getRect().contains(x, y);
        });
        if (!hitIcon && std::dynamic_pointer_cast<ui::DesktopIcon>(getFocusedWidget())) {
            clearFocusedWidget();
        }
    }

    bool DesktopWindow::onShortcutKey(const Key &key) {
        const auto horizontal = key.code == KeyCode::left || key.code == KeyCode::right;
        const auto vertical = key.code == KeyCode::up || key.code == KeyCode::down;
        if ((!horizontal && !vertical) || key.modifiers.ctrl || key.modifiers.alt || key.modifiers.super) {
            return false;
        }

        const auto &focused = getFocusedWidget();
        if (!focused) {
            return focusNextWidget();
        }

        const auto &origin = focused->getRect();
        const auto direction = key.code == KeyCode::left || key.code == KeyCode::up ? -1.0f : 1.0f;
        std::shared_ptr<ui::DesktopIcon> nearest;
        auto bestDistance = std::numeric_limits<float>::max();
        for (const auto &candidate : navigationIcons) {
            const auto icon = candidate.lock();
            if (!icon || !icon->isVisible() || !icon->isEnabled()) {
                continue;
            }
            const auto &rect = icon->getRect();
            const auto dx = (rect.x - origin.x) + (rect.width - origin.width) / 2.0f;
            const auto dy = (rect.y - origin.y) + (rect.height - origin.height) / 2.0f;
            const auto distance = dx * dx + dy * dy;
            if ((horizontal ? dx : dy) * direction > 0.0f && distance < bestDistance) {
                nearest = icon;
                bestDistance = distance;
            }
        }
        if (nearest) {
            nearest->setFocus();
        }
        return true;
    }
}
