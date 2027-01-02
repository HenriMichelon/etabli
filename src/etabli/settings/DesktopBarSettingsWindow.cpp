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

module etabli.app.desktop_bar_settings_window;

import std;
import etabli.app.desktop_bar_item;
import etabli.app.events;
import etabli.app.settings_window;
import etabli.ui.form_window;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.arrow;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.utils;

namespace etabli {
    DesktopBarSettingsWindow::DesktopBarSettingsWindow(
        Rect workspace,
        Rect rect,
        DesktopBarConfiguration configuration,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_desktop_bar_settings"),
              workspace,
              rect,
              appearance.getDesktopBarSettingsMinimumHeight(),
              appearance},
          configuration{configuration} {}

    void DesktopBarSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        const auto positionRow = createLabeledFormRow(
            appearance.getSettingsFieldHeight(),
            appearance.getDesktopBarSettingsLabelWidth(),
            _T("etabli_desktop_bar_position"));
        positionField = positionRow->create<ui::DropDownList>(ui::Alignment::FILL);
        subscribe(ui::UIEvent::OnSelectItem, positionField->id, [this](const auto &event) {
            if (event.payload.index < 0) {
                return;
            }
            const auto position = event.payload.index == 0 ? DesktopBarPosition::TOP : DesktopBarPosition::BOTTOM;
            if (configuration.position != position) {
                configuration.position = position;
                publishConfiguration();
            }
        });
        for (std::size_t index = 0; index < checks.size(); ++index) {
            const auto row = createFormRow(appearance.getSettingsFieldHeight());
            checks[index] = row->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
            const auto settings = row->create<ui::Button>(
                appearance.getDirectoryButtonResource(),
                ui::Alignment::RIGHTCENTER);
            settingsButtons[index] = settings;
            const auto settingsIcon = settings->create<ui::IconSVG>(
                appearance.getQuitIconResource(),
                ui::Alignment::CENTER,
                appearance.iconPath(appearance.getSettingsIcon()).string(),
                appearance.getIconStrokeWidth());
            settingsIcon->setScale(appearance.getIconScale());
            subscribe(ui::UIEvent::OnClick, settings->id, [this, index](const auto &) {
                if (const auto *event = getDesktopBarItemSettingsEvent(configuration.items[index])) {
                    ctx().events.push(*event);
                }
            });
            const auto addMove = [&](std::size_t destination, ui::Arrow::Orientation orientation) {
                const auto move = row->create<ui::Button>(
                    appearance.getDirectoryButtonResource(),
                    ui::Alignment::RIGHTCENTER);
                move->create<ui::Arrow>(appearance.getQuitIconResource(), ui::Alignment::CENTER, orientation);
                subscribe(ui::UIEvent::OnClick, move->id, [this, index, destination](const auto &) {
                    std::swap(configuration.items[index], configuration.items[destination]);
                    updateRows();
                    publishConfiguration();
                });
            };
            if (index + 1 < checks.size()) {
                addMove(index + 1, ui::Arrow::DOWN);
            }
            if (index > 0) {
                addMove(index - 1, ui::Arrow::UP);
            }
            labels[index] = row->create<ui::Text>(ui::Alignment::LEFTCENTER);
            subscribe(ui::UIEvent::OnStateChange, checks[index]->id, [this, index](const auto &) {
                auto &enabled = configuration.enabled(configuration.items[index]);
                const auto checked = checks[index]->getState() == ui::CheckWidget::CHECK;
                if (enabled != checked) {
                    enabled = checked;
                    publishConfiguration();
                }
            });
        }
        subscribe(DESKTOP_BAR_CONFIGURATION_CHANGED, [this](const auto &event) {
            configuration = event.payload;
            updateRows();
        });
        updateRows();
    }

    void DesktopBarSettingsWindow::updateRows() {
        const int positionIndex = configuration.position == DesktopBarPosition::TOP ? 0 : 1;
        if (positionField->getSelectedIndex() != positionIndex) {
            const auto top = _T("etabli_desktop_bar_top");
            const auto bottom = _T("etabli_desktop_bar_bottom");
            positionField->setItems({top, bottom}, positionIndex == 0 ? top : bottom);
        }
        const auto &items = configuration.items;
        for (std::size_t index = 0; index < items.size(); ++index) {
            const auto item = items[index];
            settingsButtons[index]->setEnabled(getDesktopBarItemSettingsEvent(item) != nullptr);
            switch (item) {
            case DesktopBarItem::RUNNING_APPLICATIONS:
                labels[index]->setText(_T("etabli_desktop_bar_running_applications"));
                break;
            case DesktopBarItem::DATE_TIME:
                labels[index]->setText(_T("etabli_date_time_settings"));
                break;
            case DesktopBarItem::LOGOUT:
                labels[index]->setText(_T("etabli_desktop_bar_session_actions"));
                break;
            }
            checks[index]->setState(configuration.enabled(item) ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
        }
    }

    void DesktopBarSettingsWindow::publishConfiguration() {
        ctx().events.push(DESKTOP_BAR_CONFIGURATION_CHANGED, configuration);
    }
}
