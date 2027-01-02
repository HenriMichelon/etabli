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

module etabli.app.desktop_window;

import std;
import etabli.web_link;
import etabli.app.desktop_shortcut;
import etabli.app.launcher_file;
import etabli.locale;
import etabli.native_window;
import etabli.ui.menu;
import etabli.geometry_2d;
import etabli.context;
import etabli.event_manager;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.window_event;

namespace etabli {
    DesktopWindow::DesktopWindow(const Rect &rect) : ui::Window{rect} {}

    void DesktopWindow::addNavigationIcon(const std::shared_ptr<ui::DesktopIcon> &icon) {
        std::erase_if(navigationIcons, [](const auto &candidate) { return candidate.expired(); });
        navigationIcons.push_back(icon);
    }

    bool DesktopWindow::acceptsShortcutDrop(
        float x,
        float y) const {
        return shortcutDropArea && shortcutDropArea().contains(x, y);
    }

    bool DesktopWindow::dropWebLink(
        const WebLink *link,
        float x,
        float y) {
        if (!acceptsShortcutDrop(x, y)) {
            return false;
        }
        if (link) {
            if (!isWebUrl(link->url)) {
                return false;
            }
            ctx().events.push(CREATE_DESKTOP_SHORTCUTS, {{makeWebShortcut(*link)}, Point2D{x, getRect().height - y}});
        }
        return true;
    }

    bool DesktopWindow::dropFiles(
        const std::vector<std::filesystem::path> &paths,
        float x,
        float y,
        bool,
        bool perform) {
        if (paths.empty() || !acceptsShortcutDrop(x, y)) {
            return false;
        }
        if (perform) {
            ctx().events.push(CREATE_DESKTOP_SHORTCUTS, {{}, Point2D{x, getRect().height - y}, paths});
        }
        return true;
    }

    bool DesktopWindow::dropPayload(
        const std::any &payload,
        float x,
        float y,
        bool perform) {
        const auto shortcut = std::any_cast<DesktopShortcut>(&payload);
        if (!shortcut || !acceptsShortcutDrop(x, y)) {
            return false;
        }
        if (perform) {
            ctx().events.push(CREATE_DESKTOP_SHORTCUTS, {{*shortcut}, Point2D{x, getRect().height - y}});
        }
        return true;
    }

    bool DesktopWindow::onMouseUp(
        MouseButton button,
        float x,
        float y) {
        if (button != MouseButton::right || !acceptsShortcutDrop(x, y)) {
            return false;
        }
        const auto hitIcon = std::ranges::any_of(navigationIcons, [x, y](const auto &candidate) {
            const auto icon = candidate.lock();
            return icon && icon->isVisible() && icon->getRect().contains(x, y);
        });
        if (hitIcon) {
            return false;
        }
        getNativeWindow().addUiWindow(
            std::make_shared<ui::PopupMenu>(
                Rect{x, y, 0, 0},
                [](ui::MenuBox &menu) { menu.addItem(_T("etabli_launcher_add_shortcut")); },
                [position = Point2D{x, getRect().height - y}](int index) {
                    if (index == 0) {
                        ctx().events.push(OPEN_LAUNCHER_EDITOR, {false, {}, {}, position});
                    }
                }));
        return true;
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
