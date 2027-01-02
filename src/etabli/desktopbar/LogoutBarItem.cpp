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

module etabli.app.logout_bar_item;

import std;
import etabli.app.events;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.utils;

namespace etabli {
    LogoutBarItem::LogoutBarItem(
        const theme::Theme &appearance,
        SessionActionSelection actions)
        : appearance{appearance},
          actions{actions} {}

    void LogoutBarItem::onAttach() {
        setDrawBackground(false);

        for (const auto &entry : sessionActionAppearance) {
            if (!actions.test(static_cast<std::size_t>(entry.action))) {
                continue;
            }

            const auto icon = create<ui::DesktopIcon>(
                ui::Alignment::LEFTCENTER,
                std::nullopt,
                ui::DesktopIcon::Presentation::ICON_ONLY);
            icon->setName(_T(entry.label));
            icon->setSecondaryActivationEnabled(true);
            icon->setContent({}, appearance.iconPath(entry.icon).string());
            subscribe(ui::DesktopIcon::ACTIVATED, icon->id, [action = entry.action](const auto &) {
                ctx().events.push(REQUEST_SESSION_ACTION, action);
            });
            subscribe(ui::DesktopIcon::SECONDARY_ACTIVATED, icon->id, [icon](const auto &) {
                ctx().events.push(OPEN_LOGOUT, icon->getScreenRect());
            });
        }
        resizeIcons();
    }

    void LogoutBarItem::eventAspectRatioChanged() {
        resizeIcons();
        ui::Widget::eventAspectRatioChanged();
    }

    void LogoutBarItem::resizeIcons() {
        auto *bar = getParent();
        const auto inset = bar ? bar->getPadding() + bar->getVBorder() : 0.0f;
        const auto height = std::max(0.0f, appearance.getLayout().statusBarHeight - 2 * inset);
        const auto width = height / getAspectRatio();
        const auto &icons = getChildren();
        for (const auto &icon : icons) {
            icon->setSize(width, height);
        }
        const auto count = static_cast<float>(icons.size());
        const auto spacing = getPadding() + 1.0f;
        const auto horizontalInset = getPadding() + getHBorder();
        setSize(count * width + std::max(0.0f, count - 1.0f) * spacing + 2 * horizontalInset, height);
        if (bar) {
            bar->resizeChildren();
        }
    }
}
