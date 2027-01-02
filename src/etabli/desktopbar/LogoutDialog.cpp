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

module etabli.app.logout_dialog;

import std;
import etabli.app.events;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.modal_dialog;
import etabli.ui.panel;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    LogoutDialog::LogoutDialog(
        const theme::Theme &appearance,
        std::optional<Rect> anchor)
        : ui::ModalDialog{
              _T("etabli_logout"),
              {},
              appearance.getLogoutDialogSize().width,
              appearance.getLogoutDialogSize().height},
          appearance{appearance},
          anchor{anchor} {
        setCloseButtonVisible(true);
    }

    void LogoutDialog::_eventAttach() {
        ui::ModalDialog::_eventAttach();
        auto &dialog = getDialog();
        dialog.setCloseAction([this] { requestClose(); });
        dialog.setTitleSeparatorVisible(false);
        dialog.setButtonBarVisible(false);
        if (anchor) {
            subscribe(ui::UIEvent::OnMouseDown, getNativeWindow().id, [this](const auto &event) {
                if (isVisible() && !getRect().contains(event.payload.x, event.payload.y)) {
                    requestClose();
                }
            });
        }
    }

    bool LogoutDialog::onKeyDown(KeyCode key) {
        if (key == KeyCode::escape) {
            requestClose();
            return true;
        }
        return ui::ModalDialog::onKeyDown(key);
    }

    void LogoutDialog::requestClose() {
        if (!busy) {
            ctx().events.push(CANCEL_LOGOUT);
        }
    }

    float LogoutDialog::getActionRowWidth(
        std::size_t count,
        float aspect) const {
        const auto side = appearance.getLogoutActionSide();
        const auto padding = appearance.getLogoutActionSpacing() / aspect;
        return count * (side / aspect + padding + 1) + padding;
    }

    float LogoutDialog::getActionRowHeight(float aspect) const {
        return appearance.getLogoutActionSide() + 2 * appearance.getLogoutActionSpacing() / aspect;
    }

    float LogoutDialog::getActionGridHeight(float aspect) const {
        const auto rows = (entries.size() + columnCount - 1) / columnCount;
        return rows * (getActionRowHeight(aspect) + 1);
    }

    void LogoutDialog::setActions(const std::vector<SessionAction> &actions) {
        entries.clear();
        for (const auto &entry : sessionActionAppearance) {
            if (std::ranges::find(actions, entry.action) != actions.end()) {
                entries.push_back({entry.action, entry.label, entry.icon});
            }
        }
        entries.push_back({std::nullopt, "etabli_logout_configure", appearance.getSettingsIcon()});
    }

    theme::Size LogoutDialog::measureActions() const {
        const auto &content = getDialog().getContent();
        const auto bounds = getRect();
        const auto aspect = getAspectRatio();
        const auto columns = std::min(columnCount, entries.size());
        const auto gridWidth = getActionRowWidth(columns, aspect);
        const auto chromeWidth = bounds.width - content.getWidth() + 2 * (content.getHBorder() + content.getPadding());
        const auto chromeHeight = bounds.height - content.getHeight() + 2 * content.getVBorder() +
                                  4 * content.getPadding();
        return {
            gridWidth + chromeWidth,
            getActionGridHeight(aspect) + chromeHeight + appearance.getLogoutActionSpacing()};
    }

    void LogoutDialog::placeActions(theme::Size size) {
        const auto &renderer = getRenderer();
        const auto x = anchor ? anchor->x : (renderer.getCanvasWidth() - size.width) / 2;
        auto y = (renderer.getCanvasHeight() - size.height) / 2;
        if (anchor) {
            y = anchor->y >= size.height ? anchor->y - size.height : anchor->y + anchor->height;
        }
        setRect(
            {std::clamp(x, 0.0f, std::max(0.0f, renderer.getCanvasWidth() - size.width)),
             std::clamp(y, 0.0f, std::max(0.0f, renderer.getCanvasHeight() - size.height)),
             size.width,
             size.height});
        showActions();
    }

    void LogoutDialog::showActions() {
        if (entries.empty()) {
            return;
        }

        auto &content = getDialog().getContent();
        const auto bounds = getRect();
        content.getParent()->setSize(bounds.width, bounds.height);
        const auto aspect = getAspectRatio();
        const auto side = appearance.getLogoutActionSide();
        const auto spacing = appearance.getLogoutActionSpacing();
        const auto padding = spacing / aspect;
        const auto iconSize = appearance.getLogoutActionIconSize();

        const auto grid = content.create<ui::Panel>(ui::Alignment::CENTER);
        grid->setDrawBackground(false);
        grid->setSize(getActionRowWidth(std::min(columnCount, entries.size()), aspect), getActionGridHeight(aspect));
        const auto buttonResource = std::format("width={};height={}", side / aspect, side);
        const auto iconResource = std::format("width={};height={}", iconSize / aspect, iconSize);

        for (std::size_t first = 0; first < entries.size(); first += columnCount) {
            const auto count = std::min(columnCount, entries.size() - first);
            const auto row = grid->create<ui::Panel>(ui::Alignment::TOPCENTER);
            row->setDrawBackground(false);
            row->setPadding(padding);
            row->setSize(getActionRowWidth(count, aspect), getActionRowHeight(aspect));

            for (const auto &entry : std::span{entries}.subspan(first, count)) {
                const auto button = row->create<ui::DesktopIcon>(
                    buttonResource,
                    ui::Alignment::LEFTCENTER,
                    std::nullopt,
                    ui::DesktopIcon::Presentation::BUTTON);
                button->setContent(
                    _T(entry.label),
                    appearance.iconPath(entry.icon).string(),
                    iconResource,
                    appearance.getLogoutActionLabelScale(),
                    spacing);
                buttons.push_back(button);
                subscribe(ui::DesktopIcon::ACTIVATED, button->id, [this, action = entry.action](const auto &) {
                    if (busy) {
                        return;
                    }
                    if (action) {
                        ctx().events.push(REQUEST_SESSION_ACTION, *action);
                    } else {
                        requestClose();
                        ctx().events.push(OPEN_SESSION_ACTIONS_SETTINGS);
                    }
                });
            }
        }
        grid->resizeChildren();
        entries.clear();
        show();
    }

    void LogoutDialog::setBusy() {
        busy = true;
        for (const auto &button : buttons) {
            button->setEnabled(false);
        }
    }
}
