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

module etabli.app.trash_window;

import std;
import etabli.app.events;
import etabli.app.file_operations;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.app.workbench_window;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.confirm_dialog;
import etabli.ui.dialog_box;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.grid;
import etabli.ui.icon_grid;
import etabli.ui.menu;
import etabli.ui.panel;
import etabli.ui.table;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    TrashWindow::TrashWindow(
        Rect workspace,
        Rect initialRect,
        const theme::Theme &appearance,
        const WindowStateStore &windowStates,
        const std::optional<WindowState> &saved)
        : WorkbenchWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_trash_window"),
                  .initialRect = initialRect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getDirectoryMinimumWidth(),
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance,
              saved && saved->listView,
              saved ? saved->zoom : 1.0f,
              saved && saved->showHiddenFiles},
          windowStates{windowStates},
          sortColumn{saved && saved->sortColumn == DELETION_DATE_COLUMN ? DELETION_DATE_COLUMN : 0},
          sortDescending{saved && saved->sortDescending} {}

    void TrashWindow::onAttach() {
        WorkbenchWindow::onAttach();
        subscribe(ui::FloatingWindow::OnGeometryCommitted, id, [this](const auto &) { saveState(); });
        createViews(true);
        table->addColumn(_T("etabli_column_deletion_date"), ui::Grid::AUTO_SIZE, true, false);
        table->sort(sortColumn, sortDescending ? ui::Table::SortOrder::DESCENDING : ui::Table::SortOrder::ASCENDING);
        subscribe(ui::UIEvent::OnSortColumn, table->id, [this](const auto &event) {
            const auto column = event.payload.column;
            const auto order = event.payload.order;
            if (column != table->getSortedColumn() || order != static_cast<int32>(table->getSortOrder())) {
                return;
            }
            const auto descending = order == static_cast<int32>(ui::Table::SortOrder::DESCENDING);
            if (column == sortColumn && descending == sortDescending) {
                return;
            }
            const auto selected = selectedIds();
            sortColumn = column;
            sortDescending = descending;
            sortEntries();
            showEntries(selected);
            saveState();
        });
        const auto connectMenu = [this](const ui::Widget &view) {
            subscribe(ui::UIEvent::OnMouseDown, view.id, [this](const auto &event) {
                if (event.payload.button == MouseButton::right) {
                    showMenu(event.payload.x, event.payload.y);
                }
            });
        };
        connectMenu(*table);
        connectMenu(*iconGrid);
        refresh();
    }

    void TrashWindow::refresh() {
        const auto selected = selectedIds();
        try {
            trashEntries = listTrash(showsHiddenFiles());
            sortEntries();
        } catch (const std::exception &error) {
            trashEntries.clear();
            ctx().events.push(SHOW_ERROR_DIALOG, {_T("etabli_trash_read_failed"), error.what(), weak_from_this()});
        }
        showEntries(selected);
    }

    WindowState TrashWindow::getState() const {
        return {
            .rect = getRect(),
            .listView = isListView(),
            .zoom = getZoom(),
            .showHiddenFiles = showsHiddenFiles(),
            .scrollPosition = getScrollPosition(),
            .sortColumn = sortColumn,
            .sortDescending = sortDescending,
        };
    }

    void TrashWindow::saveState() const { windowStates.save({"trash", ""}, getState()); }

    void TrashWindow::sortEntries() {
        const auto byDate = isListView() && sortColumn == DELETION_DATE_COLUMN;
        const auto descending = isListView() && sortDescending;
        std::ranges::sort(trashEntries, [byDate, descending](const TrashEntry &left, const TrashEntry &right) {
            if (byDate && left.deletionDate != right.deletionDate) {
                if (left.deletionDate.empty() || right.deletionDate.empty()) {
                    return !left.deletionDate.empty();
                }
                return descending ? right.deletionDate < left.deletionDate : left.deletionDate < right.deletionDate;
            }
            if (left.name != right.name) {
                return descending && !byDate ? right.name < left.name : left.name < right.name;
            }
            return left.id < right.id;
        });
    }

    std::set<std::string> TrashWindow::selectedIds() const {
        std::set<std::string> selected;
        for (const auto index : getSelectedIndices()) {
            if (index >= 0 && static_cast<std::size_t>(index) < entries.size()) {
                selected.insert(entries[index].id);
            }
        }
        return selected;
    }

    void TrashWindow::onNameFilterChanged() { showEntries(selectedIds()); }

    void TrashWindow::showEntries(const std::set<std::string> &selected) {
        entries.clear();
        std::ranges::copy_if(trashEntries, std::back_inserter(entries), [this](const auto &entry) {
            return matchesNameFilter(entry.name);
        });
        std::set<int32> indices;
        for (int32 index = 0; index < static_cast<int32>(entries.size()); ++index) {
            if (selected.contains(entries[index].id)) {
                indices.insert(index);
            }
        }
        if (isListView()) {
            table->setRowModel(static_cast<int32>(entries.size()), [this](int32 row, int32 column) {
                const auto &entry = entries[row];
                return std::make_shared<ui::Text>(column == DELETION_DATE_COLUMN ? entry.deletionDate : entry.name);
            });
        } else {
            const auto glyph = appearance.iconPath("etabli-file.svg").string();
            std::vector<ui::IconGridItem> items;
            items.reserve(entries.size());
            for (const auto &entry : entries) {
                items.push_back({entry.name, glyph, {}});
            }
            iconGrid->setItems(std::move(items));
        }
        setSelectedIndices(std::move(indices));
    }

    void TrashWindow::showMenu(
        float x,
        float y) {
        std::vector<TrashEntry> selected;
        for (const auto index : getSelectedIndices()) {
            if (index >= 0 && static_cast<std::size_t>(index) < entries.size()) {
                selected.push_back(entries[index]);
            }
        }
        if (selected.empty()) {
            return;
        }

        const auto origin = getRect();
        const auto popup = std::make_shared<ui::PopupMenu>(
            Rect{origin.x + x, origin.y + y, 0, 0},
            [](ui::MenuBox &menu) {
                menu.addItem(_T("etabli_trash_restore"));
                menu.addItem(_T("etabli_trash_delete_permanently"));
            },
            [self = weak_from_this(), selected = std::move(selected)](int32 selection) {
                if (const auto owner = self.lock(); owner && owner->isAttached()) {
                    auto &window = static_cast<TrashWindow &>(*owner);
                    if (selection == 0) {
                        window.applyAction(selected, TrashAction::RESTORE);
                    } else if (selection == 1) {
                        window.confirmDeletion(selected);
                    }
                }
            });
        popup->inheritStyle(*this);
        getNativeWindow().addUiWindow(popup);
    }

    void TrashWindow::confirmDeletion(const std::vector<TrashEntry> &selection) {
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            _T("etabli_trash_delete_permanently"),
            _T(selection.size() == 1 ? "etabli_trash_delete_question" : "etabli_trash_delete_selection_question"),
            std::vector<std::string>{_T("etabli_trash_delete"), _T("etabli_trash_cancel")});
        dialog->setOnClose([self = weak_from_this(), dialog = std::weak_ptr{dialog}, selection](int32 button) {
            const auto confirmation = dialog.lock();
            if (confirmation) {
                confirmation->close();
            }
            if (const auto owner = self.lock();
                owner && owner->isAttached() && button == ui::ConfirmDialog::BUTTON_CONFIRM) {
                static_cast<TrashWindow &>(*owner).applyAction(selection, TrashAction::DELETE_PERMANENTLY);
            }
        });
        dialog->add(static_cast<const ui::Window &>(*this));
        dialog->getDialog().setDefaultButton(1);
        dialog->show();
    }

    void TrashWindow::applyAction(
        const std::vector<TrashEntry> &selection,
        TrashAction action) {
        std::string failures;
        for (const auto &entry : selection) {
            try {
                entry.apply(action);
            } catch (const std::exception &error) {
                if (!failures.empty()) {
                    failures += '\n';
                }
                failures += error.what();
            }
        }
        refresh();
        if (!failures.empty()) {
            ctx().events.push(
                SHOW_ERROR_DIALOG,
                {_T(action == TrashAction::RESTORE ? "etabli_trash_restore_failed" : "etabli_trash_delete_failed"),
                 std::move(failures),
                 weak_from_this()});
        }
    }

    void TrashWindow::toggleView() {
        const auto selected = selectedIds();
        setListView(!isListView());
        sortEntries();
        showEntries(selected);
        activeView().setFocus();
        saveState();
    }

    void TrashWindow::onZoomChanged() { saveState(); }

    void TrashWindow::onHiddenFilesChanged() {
        refresh();
        saveState();
    }
}
