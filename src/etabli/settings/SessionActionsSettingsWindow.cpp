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

module etabli.app.session_actions_settings_window;

import std;
import etabli.app.events;
import etabli.app.session_actions;
import etabli.app.settings_window;
import etabli.ui.form_window;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.utils;

namespace etabli {
    SessionActionsSettingsWindow::SessionActionsSettingsWindow(
        Rect workspace,
        Rect rect,
        SessionActionSelection actions,
        bool saveExternalSession,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_desktop_bar_session_actions"),
              workspace,
              rect,
              appearance.getSessionActionsSettingsMinimumHeight(),
              appearance},
          actions{actions},
          saveExternalSession{saveExternalSession} {}

    void SessionActionsSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        const auto sessionRow = createFormRow(appearance.getSettingsFieldHeight());
        const auto saveSession = sessionRow->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
        saveSession->setState(saveExternalSession ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
        sessionRow->create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_save_session"));
        subscribe(ui::UIEvent::OnStateChange, saveSession->id, [this, saveSession](const auto &) {
            const auto checked = saveSession->getState() == ui::CheckWidget::CHECK;
            if (saveExternalSession != checked) {
                saveExternalSession = checked;
                ctx().events.push(SAVE_EXTERNAL_SESSION_CHANGED, checked);
            }
        });
        for (const auto &entry : sessionActionAppearance) {
            const auto index = static_cast<std::size_t>(entry.action);
            const auto row = createFormRow(appearance.getSettingsFieldHeight());
            const auto check = row->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
            check->setState(actions.test(index) ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
            const auto icon = row->create<ui::IconSVG>(
                appearance.getQuitIconResource(),
                ui::Alignment::LEFTCENTER,
                appearance.iconPath(entry.icon).string(),
                0.0f);
            icon->setScale(appearance.getIconScale());
            row->create<ui::Text>(ui::Alignment::LEFTCENTER, _T(entry.label));
            subscribe(ui::UIEvent::OnStateChange, check->id, [this, index, check](const auto &) {
                const auto checked = check->getState() == ui::CheckWidget::CHECK;
                if (actions.test(index) != checked) {
                    actions.set(index, checked);
                    ctx().events.push(DESKTOP_SESSION_ACTIONS_CHANGED, actions);
                }
            });
        }
    }
}
