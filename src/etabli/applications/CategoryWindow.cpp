module etabli.app.applications.category_window;

import std;
import etabli.app.keymap;
import etabli.app.workbench_window;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.ui.menu;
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
import etabli.app.applications.events;
import etabli.app.theme;
import etabli.app.applications.tool_catalog;

namespace etabli {
    CategoryWindow::CategoryWindow(
        DesktopEntry category,
        const ToolCatalog &catalog,
        std::span<const std::string> favorites,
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
          category{std::move(category)},
          catalog{catalog} {
        const auto &id = this->category.id;
        if (id.empty()) {
            tools = {ALL_APPLICATIONS_ENTRY, CATEGORIES_ENTRY};
            if (const auto *utilities = catalog.find(DesktopEntryKind::CATEGORY, UTILITIES_CATEGORY_ID)) {
                tools.push_back(*utilities);
            }
        } else {
            std::unordered_set<std::string_view> applicationIds;
            for (const auto &entry : catalog.getEntries()) {
                if (id == ALL_APPLICATIONS_ENTRY.id) {
                    if (entry.kind == DesktopEntryKind::TOOL && applicationIds.insert(entry.id).second) {
                        tools.push_back(entry);
                    }
                } else if (id == CATEGORIES_ENTRY.id) {
                    if (entry.kind == DesktopEntryKind::CATEGORY && entry.category.empty() &&
                        entry.id != UTILITIES_CATEGORY_ID) {
                        tools.push_back(entry);
                    }
                } else if (entry.category == id) {
                    tools.push_back(entry);
                }
            }
        }
        setFavorites(favorites);
    }

    void CategoryWindow::setFavorites(std::span<const std::string> favorites) {
        favoriteIds.assign(favorites.begin(), favorites.end());
        if (!category.id.empty()) {
            return;
        }

        const auto selection = iconGrid ? selectedTool() : ui::IconGrid::NO_ITEM;
        const auto selected = selection >= 0 ? std::optional{tools[selection]} : std::nullopt;
        const auto scroll = iconGrid ? getScrollPosition() : 0.0f;
        tools.erase(tools.begin(), tools.begin() + pinnedCount);
        std::vector<DesktopEntry> pins;
        for (const auto &id : favorites) {
            if (const auto *entry = catalog.find(DesktopEntryKind::TOOL, id)) {
                pins.push_back(*entry);
            }
        }
        pinnedCount = std::ssize(pins);
        tools.insert_range(tools.begin(), std::move(pins));

        if (iconGrid) {
            const auto match = std::ranges::find_if(tools, [&selected](const auto &entry) {
                return selected && selected->id == entry.id && selected->kind == entry.kind;
            });
            showEntries(match == tools.end() ? ui::IconGrid::NO_ITEM : static_cast<int32>(match - tools.begin()));
            setScrollPosition(scroll);
        }
    }

    void CategoryWindow::showFavoriteMenu(
        float x,
        float y) {
        const auto selection = selectedTool();
        if (selection < 0 || tools[selection].kind != DesktopEntryKind::TOOL) {
            return;
        }
        const auto &entry = tools[selection];
        const bool favorite = std::ranges::contains(favoriteIds, entry.id);
        const auto origin = getRect();
        getNativeWindow().addUiWindow(
            std::make_shared<ui::PopupMenu>(
                Rect{origin.x + x, origin.y + y, 0, 0},
                [favorite](ui::MenuBox &menu) {
                    menu.addItem(_T(favorite ? "etabli_remove_favorite" : "etabli_add_favorite"));
                },
                [request = ApplicationFavoriteRequest{entry.id, !favorite}](int) {
                    ctx().events.push(SET_APPLICATION_FAVORITE, request);
                }));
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
            subscribe(ui::UIEvent::OnMouseDown, view.id, [this](const auto &event) {
                if (event.payload.button == MouseButton::right) {
                    showFavoriteMenu(event.payload.x, event.payload.y);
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

    int32 CategoryWindow::selectedTool() const {
        const auto row = getSelectedIndex();
        return row < 0 || static_cast<std::size_t>(row) >= visibleTools.size() ? ui::IconGrid::NO_ITEM
                                                                               : visibleTools[row];
    }

    void CategoryWindow::onNameFilterChanged() { showEntries(selectedTool()); }

    void CategoryWindow::showEntries(int32 selection) {
        visibleTools.clear();
        int32 visibleSelection = ui::IconGrid::NO_ITEM;
        for (int32 index = 0; index < static_cast<int32>(tools.size()); ++index) {
            if (matchesNameFilter(_T(tools[index].label))) {
                if (index == selection) {
                    visibleSelection = static_cast<int32>(visibleTools.size());
                }
                visibleTools.push_back(index);
            }
        }
        if (isListView()) {
            table->setRowModel(
                static_cast<int32>(visibleTools.size()),
                [this](int32 row, int32) {
                    const auto &entry = tools[visibleTools[row]];
                    const auto name = std::make_shared<ui::Text>(_T(entry.label));
                    name->setUserData(entry);
                    return name;
                },
                visibleSelection);
            return;
        }

        const auto iconDirectory = getResourceDirectory() / "icons";
        std::vector<ui::IconGridItem> items;
        items.reserve(visibleTools.size());
        for (const auto index : visibleTools) {
            const auto &entry = tools[index];
            const auto fallback = entry.kind == DesktopEntryKind::CATEGORY ? "etabli-folder.svg"
                                                                           : "etabli-applications.svg";
            const auto path = entry.id == ALL_APPLICATIONS_ENTRY.id ? iconDirectory / entry.icon
                              : entry.icon.empty()                  ? iconDirectory / fallback
                                                                    : std::filesystem::path{entry.icon};
            items.push_back({_T(entry.label), path.string(), entry});
        }
        iconGrid->setItems(std::move(items), visibleSelection);
    }

    void CategoryWindow::toggleView() {
        const auto selection = selectedTool();
        setListView(!isListView());
        showEntries(selection);
        activeView().setFocus();
        ctx().events.push(CATEGORY_VIEW_CHANGED, id);
    }

    void CategoryWindow::onZoomChanged() { ctx().events.push(CATEGORY_VIEW_CHANGED, id); }

    void CategoryWindow::sortEntries(ui::Table::SortOrder order) {
        if (category.id.empty() || order == ui::Table::SortOrder::NONE) {
            return;
        }
        const auto selection = selectedTool();
        const auto selectedId = selection >= 0 ? tools[selection].id : std::string{};
        std::stable_sort(tools.begin() + pinnedCount, tools.end(), [order](const auto &left, const auto &right) {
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
            const auto selected = selectedTool();
            if (selected >= 0) {
                activate(tools[selected]);
                return true;
            }
        }
        return false;
    }

    void CategoryWindow::activate(const DesktopEntry &entry) {
        if (entry.kind == DesktopEntryKind::TOOL) {
            ctx().events.push(LAUNCH_TOOL, entry.id);
            return;
        }
        ctx().events.push(OPEN_CATEGORY, {entry.id, getNativeWindow().id});
    }
}
