#ifdef _WIN32
module;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

module etabli.app.settings_home_window;

import std;
#ifdef _WIN32
import etabli.app.applications.events;
#endif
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
            if (index == 0) {
                ctx().events.push(OPEN_KEYMAP, source);
            } else if (index == 1) {
                ctx().events.push(OPEN_DESKTOP_SETTINGS, source);
            } else if (index == 2) {
                ctx().events.push(OPEN_ETABLI_SETTINGS, source);
#ifdef _WIN32
            } else if (index == 3) {
                const auto result = ShellExecuteW(nullptr, L"open", L"ms-settings:", nullptr, nullptr, SW_SHOWNORMAL);
                if (reinterpret_cast<INT_PTR>(result) <= 32) {
                    ctx().events.push(TOOL_LAUNCH_FAILED, {"Windows", {}});
                }
#else
            } else if (index == 3) {
                ctx().events.push(OPEN_HARDWARE_SETTINGS, source);
#endif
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
              showHiddenFiles}, hardwareAvailable{hardwareAvailable} {}

    void SettingsHomeWindow::onAttach() {
        WorkbenchWindow::onAttach();
        createViews();
        iconGrid->setClearSelectionOnClick(true);
        table->setClearSelectionOnClick(true);
        iconGrid->setHandCursorEnabled(true);
        table->setHandCursorEnabled(true);

        const auto connect = [this](const ui::Widget &view) {
            subscribe(ui::UIEvent::OnClickItem, view.id, [this](const auto &event) {
                if (event.payload.item) {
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

    void SettingsHomeWindow::showEntries(int32 selection) {
        const std::array names{
            _T("etabli_keymap"),
            _T("etabli_desktop_settings"),
            _T("etabli_application_settings"),
#ifdef _WIN32
            _T("Windows"),
#else
            _T("etabli_hardware_settings"),
#endif
        };
        const std::array glyphs{
            appearance.getKeymapIcon(),
            appearance.getDesktopSettingsIcon(),
            appearance.getSettingsIcon(),
#ifdef _WIN32
            appearance.getSettingsIcon(),
#else
            appearance.getHardwareSettingsIcon(),
#endif
        };
        const auto directory = getResourceDirectory() / "icons";
        visibleEntries.clear();
        std::vector<ui::IconGridItem> items;
        for (int32 index = 0; index < static_cast<int32>(names.size()); ++index) {
#ifndef _WIN32
            if (index == 3 && !hardwareAvailable) {
                continue;
            }
#endif
            if (matchesNameFilter(names[index])) {
                visibleEntries.push_back(index);
                items.push_back({names[index], (directory / glyphs[index]).string(), index});
            }
        }

        if (isListView()) {
            table->setRowModel(
                static_cast<int32>(visibleEntries.size()),
                [this, names](int32 row, int32) {
                    const auto index = visibleEntries[row];
                    const auto label = std::make_shared<ui::Text>(names[index]);
                    label->setUserData(index);
                    return label;
                },
                selection);
        } else {
            iconGrid->setItems(std::move(items), selection);
        }
    }
}
