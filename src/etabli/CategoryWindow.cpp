module etabli.app.category_window;

import std;
import etabli.app.keymap;
import etabli.app.workbench_window;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.icon_grid;
import etabli.ui.table;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;
import etabli.app.events;
import etabli.app.theme;
import etabli.app.tool_catalog;

namespace etabli {
    CategoryWindow::CategoryWindow(
        DesktopEntry category,
        std::span<const DesktopEntry> entries,
        Rect workspace,
        Rect initialRect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        const theme::Theme &appearance)
        : WorkbenchWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T(category.label),
                  .initialRect = initialRect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance,
              listView,
              zoom,
              showHiddenFiles},
          category{std::move(category)} {
        for (const auto &entry : entries) {
            if (entry.category == this->category.id) {
                tools.push_back(entry);
            }
        }
    }

    void CategoryWindow::onAttach() {
        WorkbenchWindow::onAttach();
        createViews();
        iconGrid->setClearSelectionOnClick(true);
        table->setClearSelectionOnClick(true);
        iconGrid->setHandCursorEnabled(true);
        table->setHandCursorEnabled(true);

        const auto connect = [this](const ui::Widget &view) {
            subscribe(ui::UIEvent::OnClickItem, view.id, [this](const auto &event) {
                if (event.payload.item) {
                    activate(event.payload.item->template getUserData<DesktopEntry>());
                }
            });
        };
        connect(*iconGrid);
        connect(*table);

        subscribe(ui::UIEvent::OnSortColumn, table->id, [this](const auto &event) {
            sortEntries(static_cast<ui::Table::SortOrder>(event.payload.order));
        });
        showEntries(ui::IconGrid::NO_ITEM);
    }

    void CategoryWindow::showEntries(int32 selection) {
        if (isListView()) {
            table->setRowModel(
                static_cast<int32>(tools.size()),
                [this](int32 row, int32) {
                    const auto &entry = tools[row];
                    const auto name = std::make_shared<ui::Text>(_T(entry.label));
                    name->setUserData(entry);
                    return name;
                },
                selection);
            return;
        }

        const auto iconDirectory = getResourceDirectory() / "icons";
        std::vector<ui::IconGridItem> items;
        items.reserve(tools.size());
        for (const auto &entry : tools) {
            items.push_back({_T(entry.label), (iconDirectory / entry.icon).string(), entry});
        }
        iconGrid->setItems(std::move(items), selection);
    }

    void CategoryWindow::toggleView() {
        const auto selection = getSelectedIndex();
        setListView(!isListView());
        showEntries(selection);
        activeView().setFocus();
        ctx().events.push(CATEGORY_VIEW_CHANGED, id);
    }

    void CategoryWindow::onZoomChanged() { ctx().events.push(CATEGORY_VIEW_CHANGED, id); }

    void CategoryWindow::sortEntries(ui::Table::SortOrder order) {
        if (order == ui::Table::SortOrder::NONE) {
            return;
        }
        const auto selection = getSelectedIndex();
        const auto selectedId = selection >= 0 ? tools[selection].id : std::string{};
        std::ranges::stable_sort(tools, [order](const auto &left, const auto &right) {
            const auto leftName = _T(left.label);
            const auto rightName = _T(right.label);
            return order == ui::Table::SortOrder::ASCENDING ? leftName < rightName : rightName < leftName;
        });
        const auto selected = std::ranges::find(tools, selectedId, &DesktopEntry::id);
        showEntries(selected == tools.end() ? ui::Table::NO_ROW : static_cast<int32>(selected - tools.begin()));
    }

    bool CategoryWindow::onShortcutKey(const Key &key) {
        if (WorkbenchWindow::onShortcutKey(key)) {
            return true;
        }
        if (getFocusedWidget().get() == &activeView() &&
            Keymap::instance().match(ShortcutContext::APPLICATIONS, key) == ShortcutCommand::LAUNCH) {
            const auto selected = getSelectedIndex();
            if (selected >= 0) {
                activate(tools[selected]);
                return true;
            }
        }
        return false;
    }

    void CategoryWindow::activate(const DesktopEntry &entry) {
        const auto &request = entry.kind == DesktopEntryKind::TOOL ? LAUNCH_TOOL : OPEN_CATEGORY;
        ctx().events.push(request, entry.id);
    }
}
