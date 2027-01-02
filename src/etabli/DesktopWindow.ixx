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
