module etabli.app.etabli_settings_home_window;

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
    EtabliSettingsHomeWindow::EtabliSettingsHomeWindow(
        Rect workspace,
        Rect rect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        const theme::Theme &appearance)
        : WorkbenchWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_application_settings"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height},
              appearance,
              listView,
              zoom,
              showHiddenFiles} {}

    void EtabliSettingsHomeWindow::onAttach() {
        WorkbenchWindow::onAttach();
        createViews();
        iconGrid->setClearSelectionOnClick(true);
        table->setClearSelectionOnClick(true);
        iconGrid->setHandCursorEnabled(true);
        table->setHandCursorEnabled(true);

        const auto open = [](const auto &event) {
            if (event.payload.item) {
                ctx().events.push(*event.payload.item->template getUserData<const Event<> *>());
            }
        };
        subscribe(ui::UIEvent::OnClickItem, iconGrid->id, open);
        subscribe(ui::UIEvent::OnClickItem, table->id, open);
        showEntries(ui::IconGrid::NO_ITEM);
    }

    bool EtabliSettingsHomeWindow::onShortcutKey(const Key &key) {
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

    void EtabliSettingsHomeWindow::toggleView() {
        const auto selection = getSelectedIndex();
        setListView(!isListView());
        showEntries(selection);
        activeView().setFocus();
        ctx().events.push(SETTINGS_VIEW_CHANGED, id);
    }

    void EtabliSettingsHomeWindow::onZoomChanged() { ctx().events.push(SETTINGS_VIEW_CHANGED, id); }

    void EtabliSettingsHomeWindow::onNameFilterChanged() { showEntries(ui::IconGrid::NO_ITEM); }

    void EtabliSettingsHomeWindow::showEntries(int32 selection) {
        const std::array candidates{
            Entry{_T("etabli_theme_settings"), appearance.getSettingsIcon(), &OPEN_THEME_SETTINGS},
        };
        entries.clear();
        for (const auto &entry : candidates) {
            if (matchesNameFilter(entry.label)) {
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
        const auto icons = getResourceDirectory() / "icons";
        for (const auto &entry : entries) {
            items.push_back({entry.label, (icons / entry.icon).string(), entry.open});
        }
        iconGrid->setItems(std::move(items), selection);
    }

    void EtabliSettingsHomeWindow::openEntry(int32 index) const {
        if (index >= 0 && static_cast<std::size_t>(index) < entries.size()) {
            ctx().events.push(*entries[index].open);
        }
    }
}
