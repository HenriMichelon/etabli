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

module etabli.app.applications.category_window;

import std;
import etabli.app.desktop_shortcut;
import etabli.app.folder_icons;
import etabli.app.launcher_file;
import vireo;
import etabli.resources.image;
import etabli.resources.image_manager;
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
import etabli.ui.tooltip;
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
    namespace {
        std::string getEntryIcon(const DesktopEntry &entry) {
            if (entry.kind != DesktopEntryKind::CATEGORY) {
                return entry.icon.empty() ? "etabli-applications.svg" : entry.icon;
            }
            auto name = std::string_view{entry.id};
            if (const auto slash = name.rfind('/'); slash != std::string_view::npos) {
                name.remove_prefix(slash + 1);
            }
            if (const auto colon = name.find(':'); colon != std::string_view::npos) {
                name.remove_prefix(colon + 1);
            }
            if (const auto *icon = getCategoryFolderIcon(name, entry.label)) {
                return icon;
            }
            return entry.icon.empty() ? "etabli-folder.svg" : entry.icon;
        }
    }

    CategoryWindow::CategoryWindow(
        DesktopEntry category,
        const ToolCatalog &catalog,
        std::span<const std::string> favorites,
        Rect workspace,
        Rect initialRect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        const theme::Theme &appearance,
        ui::TooltipManager &tooltips)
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
              showHiddenFiles,
              true},
          category{std::move(category)},
          catalog{catalog},
          tooltips{tooltips},
          favoriteIds{
              favorites.begin(),
              favorites.end()} {
        populateTools();
    }

    void CategoryWindow::populateTools() {
        tools.clear();
        const auto &id = this->category.id;
        if (id.empty()) {
            for (const auto &favorite : favoriteIds) {
                if (const auto *entry = catalog.find(DesktopEntryKind::TOOL, favorite)) {
                    tools.push_back(*entry);
                }
            }
            tools.push_back(ALL_APPLICATIONS_ENTRY);
            tools.push_back(CATEGORIES_ENTRY);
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
    }

    void CategoryWindow::setFavorites(std::span<const std::string> favorites) {
        favoriteIds.assign(favorites.begin(), favorites.end());
        if (category.id.empty()) {
            refreshCatalog();
        }
    }

    void CategoryWindow::refreshCatalog() {
        const auto selection = iconGrid ? selectedTool() : ui::IconGrid::NO_ITEM;
        const auto selected = selection >= 0 ? std::optional{tools[selection]} : std::nullopt;
        const auto scroll = iconGrid ? getScrollPosition() : 0.0f;
        populateTools();
        applySort();

        if (iconGrid) {
            const auto match = std::ranges::find_if(tools, [&selected](const auto &entry) {
                return selected && selected->id == entry.id && selected->kind == entry.kind;
            });
            showEntries(match == tools.end() ? ui::IconGrid::NO_ITEM : static_cast<int32>(match - tools.begin()));
            setScrollPosition(scroll);
        }
    }

    std::optional<DesktopShortcut> CategoryWindow::getDesktopShortcut(int32 row) const {
        if (row < 0 || static_cast<std::size_t>(row) >= visibleTools.size()) {
            return std::nullopt;
        }
        const auto &entry = tools[visibleTools[row]];
        const bool category = entry.kind == DesktopEntryKind::CATEGORY;
        auto shortcut = makeInternalShortcut(
            _T(entry.label),
            category ? "category" : "app",
            entry.id,
            getEntryIcon(entry));
        shortcut.description = _T(entry.description);
        return shortcut;
    }

    void CategoryWindow::showEntryMenu(
        float x,
        float y) {
        using Action = std::pair<std::string, std::function<void()>>;
        std::vector<Action> actions;
        const auto row = getItemAt(x, y);
        if (const auto shortcut = getDesktopShortcut(row)) {
            const auto &entry = tools[visibleTools[row]];
            actions.emplace_back(_T("etabli_show_on_desktop"), [shortcut = *shortcut] {
                ctx().events.push(CREATE_DESKTOP_SHORTCUTS, {{shortcut}});
            });
            if (entry.kind == DesktopEntryKind::TOOL) {
                const bool favorite = std::ranges::contains(favoriteIds, entry.id);
                actions.emplace_back(
                    _T(favorite ? "etabli_remove_favorite" : "etabli_add_favorite"),
                    [request = ApplicationFavoriteRequest{entry.id, !favorite}] {
                        ctx().events.push(SET_APPLICATION_FAVORITE, request);
                    });
                if (entry.target.extension() == ".desktop") {
                    actions.emplace_back(
                        _T("etabli_launcher_edit"),
                        [request = LauncherRequest{true, entry.target, entry.id}] {
                            ctx().events.push(OPEN_LAUNCHER_EDITOR, request);
                        });
                }
#ifdef _WIN32
                if (ToolCatalog::canLaunchElevated(entry)) {
                    actions.emplace_back(_T("etabli_run_as_administrator"), [id = entry.id] {
                        ctx().events.push(LAUNCH_TOOL_ELEVATED, id);
                    });
                }
#endif
            }
        }
        actions.emplace_back(_T("etabli_launcher_add_application"), [] {
            ctx().events.push(OPEN_LAUNCHER_EDITOR, {true});
        });
        auto entries = std::make_shared<const std::vector<Action>>(std::move(actions));
        const auto origin = getRect();
        getNativeWindow().addUiWindow(
            std::make_shared<ui::PopupMenu>(
                Rect{origin.x + x, origin.y + y, 0, 0},
                [entries](ui::MenuBox &menu) {
                    for (const auto &[label, action] : *entries) {
                        menu.addItem(label);
                    }
                },
                [entries](int index) {
                    if (index >= 0 && static_cast<std::size_t>(index) < entries->size()) {
                        (*entries)[index].second();
                    }
                }));
    }

    void CategoryWindow::onAttach() {
        WorkbenchWindow::onAttach();
        createViews();
        iconGrid->setTooltipManager(tooltips, true);
        useItemClickPreference();
        iconGrid->setHandCursorEnabled(true);
        table->setHandCursorEnabled(true);

        const auto connect = [this](const ui::Widget &view) {
            subscribe(ui::UIEvent::OnClickItem, view.id, [this](const auto &event) {
                if (event.payload.item && activatesOnItemClick(event.payload.doubleClick)) {
                    const auto command = Keymap::instance().matchClick(
                        ShortcutContext::FILE_SELECTION,
                        event.payload.modifiers);
                    activate(
                        event.payload.item->template getUserData<DesktopEntry>(),
                        command == ShortcutCommand::OPEN_IN_CURRENT_WINDOW);
                }
            });
            subscribe(ui::UIEvent::OnMouseDown, view.id, [this](const auto &event) {
                if (event.payload.button == MouseButton::right) {
                    showEntryMenu(event.payload.x, event.payload.y);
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

        std::vector<ui::IconGridItem> items;
        items.reserve(visibleTools.size());
        for (const auto index : visibleTools) {
            const auto &entry = tools[index];
            auto path = std::filesystem::path{getEntryIcon(entry)};
            if (!path.has_parent_path()) {
                path = appearance.iconPath(path);
            }
            std::shared_ptr<const Image> icon;
            if (!entry.iconPng.empty()) {
                icon = ctx().images.create(entry.iconPng, entry.id, vireo::ImageFormat::R8G8B8A8_SRGB);
            }
            items.push_back({_T(entry.label), path.string(), entry, false, std::move(icon), _T(entry.description)});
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
        sortOrder = order;
        refreshCatalog();
    }

    void CategoryWindow::applySort() {
        if (sortOrder == ui::Table::SortOrder::NONE) {
            return;
        }
        std::stable_sort(tools.begin(), tools.end(), [order = sortOrder](const auto &left, const auto &right) {
            const auto leftName = _T(left.label);
            const auto rightName = _T(right.label);
            return order == ui::Table::SortOrder::ASCENDING ? leftName < rightName : rightName < leftName;
        });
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

    void CategoryWindow::activate(
        const DesktopEntry &entry,
        bool inCurrentWindow) {
        if (entry.kind == DesktopEntryKind::TOOL) {
            ctx().events.push(LAUNCH_TOOL, entry.id);
            return;
        }
        ctx().events.push(
            OPEN_CATEGORY,
            {entry.id,
             getNativeWindow().id,
             inCurrentWindow ? std::static_pointer_cast<ui::FloatingWindow>(shared_from_this()) : nullptr});
    }
}
