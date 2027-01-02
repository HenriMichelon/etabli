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

module etabli.app.desktop_settings_home_window;

import std;
import etabli.app.desktop_shortcut;
import etabli.app.events;
import etabli.app.keymap;
import etabli.app.theme;
import etabli.app.workbench_window;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.types;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.floating_window;
import etabli.ui.icon_grid;
import etabli.ui.table;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    DesktopSettingsHomeWindow::DesktopSettingsHomeWindow(
        Rect workspace,
        Rect rect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        bool displaySettingsAvailable,
        const theme::Theme &appearance,
        bool managedIdleAvailable)
        : DesktopSettingsHomeWindow{
              workspace,
              rect,
              listView,
              zoom,
              showHiddenFiles,
              displaySettingsAvailable,
              appearance,
              managedIdleAvailable,
              false} {}

    DesktopSettingsHomeWindow::DesktopSettingsHomeWindow(
        Rect workspace,
        Rect rect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        const theme::Theme &appearance)
        : DesktopSettingsHomeWindow{
              workspace,
              rect,
              listView,
              zoom,
              showHiddenFiles,
              false,
              appearance,
              true,
              true} {}

    DesktopSettingsHomeWindow::DesktopSettingsHomeWindow(
        Rect workspace,
        Rect rect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        bool displaySettingsAvailable,
        const theme::Theme &appearance,
        bool managedIdleAvailable,
        bool hardware)
        : WorkbenchWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T(hardware ? "etabli_hardware_settings" : "etabli_desktop_settings"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height},
              appearance,
              listView,
              zoom,
              showHiddenFiles,
              true},
          displaySettingsAvailable{displaySettingsAvailable},
          managedIdleAvailable{managedIdleAvailable},
          hardware{hardware} {}

    void DesktopSettingsHomeWindow::onAttach() {
        WorkbenchWindow::onAttach();
        createViews();
        connectDesktopShortcutMenu();
        useItemClickPreference();
        iconGrid->setHandCursorEnabled(true);
        table->setHandCursorEnabled(true);

        const auto open = [this](const auto &event) {
            if (event.payload.item && activatesOnItemClick(event.payload.doubleClick)) {
                const auto command = Keymap::instance().matchClick(
                    ShortcutContext::FILE_SELECTION,
                    event.payload.modifiers);
                ctx().events.push(
                    *event.payload.item->template getUserData<const Event<SettingsWindowSource> *>(),
                    command == ShortcutCommand::OPEN_IN_CURRENT_WINDOW
                        ? std::static_pointer_cast<ui::FloatingWindow>(shared_from_this())
                        : nullptr);
            }
        };
        subscribe(ui::UIEvent::OnClickItem, iconGrid->id, open);
        subscribe(ui::UIEvent::OnClickItem, table->id, open);
        showEntries(ui::IconGrid::NO_ITEM);
    }

    bool DesktopSettingsHomeWindow::onShortcutKey(const Key &key) {
        if (WorkbenchWindow::onShortcutKey(key)) {
            return true;
        }
        if (getFocusedWidget().get() == &activeView() && getSelectedIndex() >= 0 &&
            Keymap::instance().match(ShortcutContext::CONTROLS, key) == ShortcutCommand::ACTIVATE_CONTROL) {
            openEntry(getSelectedIndex());
            return true;
        }
        return false;
    }

    void DesktopSettingsHomeWindow::toggleView() {
        const auto selection = getSelectedIndex();
        setListView(!isListView());
        showEntries(selection);
        activeView().setFocus();
        ctx().events.push(SETTINGS_VIEW_CHANGED, id);
    }

    void DesktopSettingsHomeWindow::onZoomChanged() { ctx().events.push(SETTINGS_VIEW_CHANGED, id); }

    void DesktopSettingsHomeWindow::onNameFilterChanged() { showEntries(ui::IconGrid::NO_ITEM); }

    void DesktopSettingsHomeWindow::showEntries(int32 selection) {
        const std::array candidates{
            Entry{
                _T("etabli_desktop_bar_settings"),
                appearance.getDesktopBarSettingsIcon(),
                "desktop-bar",
                &OPEN_DESKTOP_BAR_SETTINGS},
            Entry{_T("etabli_volumes_settings"), "etabli-disk.svg", "volumes", &OPEN_VOLUMES_SETTINGS},
            Entry{
                _T("etabli_display_settings"),
                appearance.getDisplaySettingsIcon(),
                "display",
                &OPEN_DISPLAY_SETTINGS},
            Entry{
                _T("etabli_lock_screen_settings"),
                appearance.getLockScreenSettingsIcon(),
                "lock-screen",
                &OPEN_LOCK_SCREEN_SETTINGS},
            Entry{_T("etabli_input_settings"), appearance.getInputSettingsIcon(), "input", &OPEN_INPUT_SETTINGS},
            Entry{_T("etabli_power_settings"), appearance.getPowerSettingsIcon(), "power", &OPEN_POWER_SETTINGS},
        };
        entries.clear();
        for (const auto &entry : candidates) {
            const bool available = hardware ? (entry.open == &OPEN_POWER_SETTINGS || entry.open == &OPEN_INPUT_SETTINGS)
                                            : entry.open == &OPEN_DESKTOP_BAR_SETTINGS ||
                                                  entry.open == &OPEN_VOLUMES_SETTINGS ||
                                                  (entry.open == &OPEN_DISPLAY_SETTINGS && displaySettingsAvailable) ||
                                                  (entry.open == &OPEN_LOCK_SCREEN_SETTINGS && managedIdleAvailable);
            if (available && matchesNameFilter(entry.label)) {
                entries.push_back(entry);
            }
        }
        if (isListView()) {
            table->setRowModel(
                static_cast<int32>(entries.size()),
                [this](int32 row, int32) {
                    const auto &entry = entries[row];
                    const auto label = std::make_shared<ui::Text>(entry.label);
                    label->setUserData(entry.open);
                    return label;
                },
                selection);
            return;
        }

        std::vector<ui::IconGridItem> items;
        for (const auto &entry : entries) {
            items.push_back({entry.label, appearance.iconPath(entry.icon).string(), entry.open});
        }
        iconGrid->setItems(std::move(items), selection);
    }

    std::optional<DesktopShortcut> DesktopSettingsHomeWindow::getDesktopShortcut(int32 row) const {
        if (row < 0 || static_cast<std::size_t>(row) >= entries.size()) {
            return std::nullopt;
        }
        const auto &entry = entries[row];
        return makeInternalShortcut(entry.label, "settings", entry.shortcutId, entry.icon);
    }

    void DesktopSettingsHomeWindow::openEntry(int32 index) const {
        if (index >= 0 && static_cast<std::size_t>(index) < entries.size()) {
            ctx().events.push(*entries[index].open, {});
        }
    }
}
