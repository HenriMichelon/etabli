module etabli.app.settings_home_window;

import std;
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
        void openEntry(int32 index) {
            if (index == 0) {
                ctx().events.push(OPEN_KEYMAP);
            } else if (index == 1) {
                ctx().events.push(OPEN_DESKTOP_SETTINGS);
            }
        }
    }

    SettingsHomeWindow::SettingsHomeWindow(
        Rect workspace,
        Rect rect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        const theme::Theme &appearance)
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
              showHiddenFiles} {}

    void SettingsHomeWindow::onAttach() {
        WorkbenchWindow::onAttach();
        createViews();
        iconGrid->setClearSelectionOnClick(true);
        table->setClearSelectionOnClick(true);
        iconGrid->setHandCursorEnabled(true);
        table->setHandCursorEnabled(true);

        const auto connect = [this](const ui::Widget &view) {
            subscribe(ui::UIEvent::OnClickItem, view.id, [](const auto &event) {
                if (event.payload.item) {
                    openEntry(event.payload.index);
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
            openEntry(getSelectedIndex());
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

    void SettingsHomeWindow::showEntries(int32 selection) {
        if (isListView()) {
            table->setRowModel(
                2,
                [](int32 row, int32) {
                    return std::make_shared<ui::Text>(_T(row == 0 ? "etabli_keymap" : "etabli_desktop_settings"));
                },
                selection);
            return;
        }

        iconGrid->setItems(
            {{_T("etabli_keymap"), (getResourceDirectory() / "icons" / appearance.getKeymapIcon()).string(), {}},
             {_T("etabli_desktop_settings"),
              (getResourceDirectory() / "icons" / appearance.getDesktopSettingsIcon()).string(),
              {}}},
            selection);
    }
}
