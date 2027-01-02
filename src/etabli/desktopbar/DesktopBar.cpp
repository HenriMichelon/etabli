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

module etabli.app.desktop_bar;

import std;
import etabli.app.date_time_bar_item;
import etabli.app.desktop_bar_item;
import etabli.app.events;
import etabli.app.logout_bar_item;
import etabli.app.running_applications_bar_item;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.icon_svg;
import etabli.ui.box;
import etabli.ui.menu;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    DesktopBar::DesktopBar(
        const theme::Theme &appearance,
        std::string dateFormat,
        std::string timeFormat,
        DesktopBarConfiguration configuration,
        bool localSession)
        : appearance{appearance},
          dateFormat{std::move(dateFormat)},
          timeFormat{std::move(timeFormat)},
          configuration{configuration},
          localSession{localSession} {}

    void DesktopBar::onAttach() {
        setLayoutDirection(TextDirection::LTR);
        setPadding(appearance.getLayout().statusBarPadding);
        const auto iconPath = appearance.iconPath("etabli.svg");
        const auto logo = create<ui::IconSVG>(ui::Alignment::LEFTCENTER, iconPath.string(), 0.0f);
        const auto inset = getPadding() + getVBorder();
        const auto height = std::max(0.0f, appearance.getLayout().statusBarHeight - 2.0f * inset);
        logo->setSize(height / getAspectRatio(), height);
        items.clear();
        updateItems();
        create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_title"));
        subscribe(DESKTOP_DATE_FORMAT_CHANGED, [this](const auto &event) { dateFormat = event.payload; });
        subscribe(DESKTOP_TIME_FORMAT_CHANGED, [this](const auto &event) { timeFormat = event.payload; });
        subscribe(DESKTOP_BAR_CONFIGURATION_CHANGED, [this](const auto &event) {
            configuration.position = event.payload.position;
            configuration.items = event.payload.items;
            configuration.enabledItems = event.payload.enabledItems;
            updateItems();
        });
        subscribe(DESKTOP_SESSION_ACTIONS_CHANGED, [this](const auto &event) {
            configuration.sessionActions = event.payload;
            updateItems();
        });
    }

    void DesktopBar::setAvailableSessionActions(SessionActionSelection actions) {
        if (availableSessionActions != actions) {
            availableSessionActions = actions;
            updateItems();
        }
    }

    bool DesktopBar::eventMouseUp(
        MouseButton button,
        float x,
        float y) {
        if (ui::Box::eventMouseUp(button, x, y)) {
            return true;
        }
        if (button == MouseButton::right && isEnabled() && isVisible() && getRect().contains(x, y)) {
            for (const auto &[item, widget] : items) {
                if (item != DesktopBarItem::LOGOUT && widget->isVisible() && widget->isEnabled() &&
                    widget->getRect().contains(x, y)) {
                    showItemMenu(item, x, y);
                    return true;
                }
            }
        }
        return false;
    }

    void DesktopBar::showItemMenu(
        DesktopBarItem item,
        float x,
        float y) {
        const auto *settings = getDesktopBarItemSettingsEvent(item);
        const auto removeLabel = _T("etabli_desktop_bar_remove");
        const auto configureLabel = _T("etabli_logout_configure");
        auto &window = getWindow();
        const auto &origin = window.getRect();
        const Rect anchor{origin.x + x, origin.y + y, 0, 0};
        const auto popup = std::make_shared<ui::PopupMenu>(
            anchor,
            [removeLabel, configureLabel, settings](ui::MenuBox &menu) {
                menu.addItem(removeLabel);
                const auto index = menu.addItem(configureLabel);
                menu.getItem(index)->setEnabled(settings != nullptr);
            },
            [self = weak_from_this(), item, settings](int index) {
                if (index == 0) {
                    if (const auto owner = self.lock()) {
                        auto configuration = static_cast<DesktopBar &>(*owner).configuration;
                        configuration.enabled(item) = false;
                        ctx().events.push(DESKTOP_BAR_CONFIGURATION_CHANGED, configuration);
                    }
                } else if (index == 1 && settings) {
                    ctx().events.push(*settings);
                }
            });
        popup->showIn(window);
    }

    void DesktopBar::updateItems() {
        for (const auto &entry : items) {
            remove(entry.second);
        }
        items.clear();
        for (const auto item : configuration.items) {
            if (!configuration.enabled(item)) {
                continue;
            }

            std::shared_ptr<ui::Widget> widget;
            switch (item) {
            case DesktopBarItem::RUNNING_APPLICATIONS:
                widget = std::make_shared<RunningApplicationsBarItem>(appearance);
                break;
            case DesktopBarItem::DATE_TIME:
                widget = std::make_shared<DateTimeBarItem>(appearance, dateFormat, timeFormat);
                break;
            case DesktopBarItem::LOGOUT: {
                auto actions = configuration.sessionActions;
                if (localSession) {
                    actions.reset();
                    actions.set(static_cast<std::size_t>(SessionAction::LOGOUT));
                } else if (availableSessionActions) {
                    actions &= *availableSessionActions;
                }
                if (actions.none()) {
                    continue;
                }
                widget = std::make_shared<LogoutBarItem>(appearance, actions);
                break;
            }
            }
            items.emplace_back(item, addAfter(widget, nullptr, ui::Alignment::RIGHTCENTER));
        }
    }
}
