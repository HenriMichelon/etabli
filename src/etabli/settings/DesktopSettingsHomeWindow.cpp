module etabli.app.desktop_settings_home_window;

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
    DesktopSettingsHomeWindow::DesktopSettingsHomeWindow(
        Rect workspace,
        Rect rect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        const theme::Theme &appearance)
        : WorkbenchWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_desktop_settings"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height},
              appearance,
              listView,
              zoom,
              showHiddenFiles} {}

    void DesktopSettingsHomeWindow::onAttach() {
        WorkbenchWindow::onAttach();
        createViews();
        iconGrid->setClearSelectionOnClick(true);
        table->setClearSelectionOnClick(true);
        iconGrid->setHandCursorEnabled(true);
        table->setHandCursorEnabled(true);

        const auto open = [](const auto &event) {
            if (event.payload.item) {
                ctx().events.push(OPEN_DATE_TIME_SETTINGS);
            }
        };
        subscribe(ui::UIEvent::OnClickItem, iconGrid->id, open);
        subscribe(ui::UIEvent::OnClickItem, table->id, open);
        showEntry(ui::IconGrid::NO_ITEM);
    }

    bool DesktopSettingsHomeWindow::onShortcutKey(const Key &key) {
        if (WorkbenchWindow::onShortcutKey(key)) {
            return true;
        }
        if (getFocusedWidget().get() == &activeView() && getSelectedIndex() >= 0 &&
            Keymap::instance().match(ShortcutContext::CONTROLS, key) == ShortcutCommand::ACTIVATE_CONTROL) {
            ctx().events.push(OPEN_DATE_TIME_SETTINGS);
            return true;
        }
        return false;
    }

    void DesktopSettingsHomeWindow::toggleView() {
        const auto selection = getSelectedIndex();
        setListView(!isListView());
        showEntry(selection);
        activeView().setFocus();
        ctx().events.push(SETTINGS_VIEW_CHANGED, id);
    }

    void DesktopSettingsHomeWindow::onZoomChanged() { ctx().events.push(SETTINGS_VIEW_CHANGED, id); }

    void DesktopSettingsHomeWindow::onNameFilterChanged() { showEntry(ui::IconGrid::NO_ITEM); }

    void DesktopSettingsHomeWindow::showEntry(int32 selection) {
        if (!matchesNameFilter(_T("etabli_date_time_settings"))) {
            table->setRowModel(0, {});
            iconGrid->setItems({});
            return;
        }
        if (isListView()) {
            table->setRowModel(
                1,
                [](int32, int32) { return std::make_shared<ui::Text>(_T("etabli_date_time_settings")); },
                selection);
            return;
        }

        iconGrid->setItems(
            {{_T("etabli_date_time_settings"),
              (getResourceDirectory() / "icons" / appearance.getDateTimeSettingsIcon()).string(),
              {}}},
            selection);
    }
}
