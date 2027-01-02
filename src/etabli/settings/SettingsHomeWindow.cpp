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

module etabli.app.settings_home_window;

import std;
import etabli.app.desktop_shortcut;
import etabli.app.applications.events;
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
import etabli.ui.icon_grid;
import etabli.ui.table;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    namespace {
        void openEntry(
            int32 index,
            const SettingsWindowSource &source = {}) {
            constexpr std::array ids{
                "keymap",
                "desktop",
                "application",
                "default-applications",
#ifdef _WIN32
                "windows"
#else
                "hardware"
#endif
            };
            try {
                openSettingsShortcut(ids[index], source);
            } catch (const std::exception &error) {
                ctx().events.push(TOOL_LAUNCH_FAILED, {"Windows", error.what()});
            }
        }
    }

    SettingsHomeWindow::SettingsHomeWindow(
        Rect workspace,
        Rect rect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        const theme::Theme &appearance,
        bool hardwareAvailable)
        : WorkbenchWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_settings"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height},
              appearance,
              listView,
              zoom,
              showHiddenFiles,
              true},
          hardwareAvailable{hardwareAvailable} {}

    void SettingsHomeWindow::onAttach() {
        WorkbenchWindow::onAttach();
        createViews();
        connectDesktopShortcutMenu();
        useItemClickPreference();
        iconGrid->setHandCursorEnabled(true);
        table->setHandCursorEnabled(true);

        const auto connect = [this](const ui::Widget &view) {
            subscribe(ui::UIEvent::OnClickItem, view.id, [this](const auto &event) {
                if (event.payload.item && activatesOnItemClick(event.payload.doubleClick)) {
                    const auto command = Keymap::instance().matchClick(
                        ShortcutContext::FILE_SELECTION,
                        event.payload.modifiers);
                    openEntry(
                        event.payload.item->template getUserData<int32>(),
                        command == ShortcutCommand::OPEN_IN_CURRENT_WINDOW
                            ? std::static_pointer_cast<ui::FloatingWindow>(shared_from_this())
                            : nullptr);
                }
            });
        };
        connect(*iconGrid);
        connect(*table);
        showEntries(ui::IconGrid::NO_ITEM);
    }

    bool SettingsHomeWindow::onShortcutKey(const Key &key) {
        if (WorkbenchWindow::onShortcutKey(key)) {
            return true;
        }
        if (getFocusedWidget().get() == &activeView() && getSelectedIndex() >= 0 &&
            Keymap::instance().match(ShortcutContext::CONTROLS, key) == ShortcutCommand::ACTIVATE_CONTROL) {
            openEntry(visibleEntries[getSelectedIndex()]);
            return true;
        }
        return false;
    }

    void SettingsHomeWindow::toggleView() {
        const auto selection = getSelectedIndex();
        setListView(!isListView());
        showEntries(selection);
        activeView().setFocus();
        ctx().events.push(SETTINGS_VIEW_CHANGED, id);
    }

    void SettingsHomeWindow::onZoomChanged() { ctx().events.push(SETTINGS_VIEW_CHANGED, id); }

    void SettingsHomeWindow::onNameFilterChanged() { showEntries(ui::IconGrid::NO_ITEM); }

    std::array<
        DesktopShortcut,
        5>
    SettingsHomeWindow::getShortcuts() const {
        return {
            makeInternalShortcut(_T("etabli_keymap"), "settings", "keymap", appearance.getKeymapIcon()),
            makeInternalShortcut(
                _T("etabli_desktop_settings"),
                "settings",
                "desktop",
                appearance.getDesktopSettingsIcon()),
            makeInternalShortcut(
                _T("etabli_application_settings"),
                "settings",
                "application",
                appearance.getSettingsIcon()),
            makeInternalShortcut(
                _T("etabli_default_applications"),
                "settings",
                "default-applications",
                appearance.getSettingsIcon()),
#ifdef _WIN32
            makeInternalShortcut("Windows", "settings", "windows", appearance.getSettingsIcon()),
#else
            makeInternalShortcut(
                _T("etabli_hardware_settings"),
                "settings",
                "hardware",
                appearance.getHardwareSettingsIcon()),
#endif
        };
    }

    std::optional<DesktopShortcut> SettingsHomeWindow::getDesktopShortcut(int32 row) const {
        if (row < 0 || static_cast<std::size_t>(row) >= visibleEntries.size()) {
            return std::nullopt;
        }
        return getShortcuts()[visibleEntries[row]];
    }

    void SettingsHomeWindow::showEntries(int32 selection) {
        const auto shortcuts = getShortcuts();
        visibleEntries.clear();
        std::vector<ui::IconGridItem> items;
        for (int32 index = 0; index < static_cast<int32>(shortcuts.size()); ++index) {
#ifndef _WIN32
            if (index == 4 && !hardwareAvailable) {
                continue;
            }
#endif
            if (matchesNameFilter(shortcuts[index].label)) {
                visibleEntries.push_back(index);
                items.push_back({shortcuts[index].label, appearance.iconPath(shortcuts[index].icon).string(), index});
            }
        }

        if (isListView()) {
            table->setRowModel(
                static_cast<int32>(visibleEntries.size()),
                [this, shortcuts](int32 row, int32) {
                    const auto index = visibleEntries[row];
                    const auto label = std::make_shared<ui::Text>(shortcuts[index].label);
                    label->setUserData(index);
                    return label;
                },
                selection);
        } else {
            iconGrid->setItems(std::move(items), selection);
        }
    }
}
