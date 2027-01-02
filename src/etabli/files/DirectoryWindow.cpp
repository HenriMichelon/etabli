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

module;

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

module etabli.app.directory_window;

import std;
import etabli.app.thumbnail_cache;
import etabli.resources.thumbnail_image;
import etabli.app.desktop_shortcut;
import etabli.app.folder_icons;
import etabli.ui.directory_views;
import etabli.app.keymap;
import etabli.app.workbench_window;
import etabli.ui.icon;
import etabli.app.events;
import etabli.app.applications.events;
import etabli.app.file_operations;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.context;
import etabli.directory_watcher;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.locale;
import etabli.main_loop;
import etabli.native_window;
import etabli.resources.unique;
import etabli.signal_manager;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.confirm_dialog;
import etabli.ui.core;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.icon_grid;
import etabli.ui.icon_svg;
import etabli.ui.menu;
import etabli.ui.modal_dialog;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.value_select;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.text_input_dialog;
import etabli.ui.table;
import etabli.types;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    namespace {
        bool isHidden(const std::filesystem::path &path) {
#ifdef _WIN32
            if (path.filename().native().starts_with(L'.')) {
                return true;
            }
            const auto attributes = GetFileAttributesW(path.c_str());
            return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_HIDDEN) != 0;
#else
            return path.filename().native().starts_with('.');
#endif
        }
    }

    DirectoryWindow::DirectoryWindow(
        std::string title,
        std::vector<std::filesystem::path> roots,
        Rect workspace,
        Rect initialRect,
        const theme::Theme &appearance,
        FileClipboard &clipboard,
        const WindowStateStore &windowStates,
        ThumbnailCache &thumbnails,
        WindowStateKey locationKey,
        WindowStateKey columnStateKey,
        std::array<
            float,
            4> columnWidths,
        std::optional<std::filesystem::path> initialDirectory,
        std::optional<WindowState> initialState)
        : WorkbenchWindow{
              ui::FloatingWindowConfiguration{
                  .title = title,
                  .initialRect = initialRect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getDirectoryMinimumWidth(),
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance,
              false,
              1.0f,
              false,
              true},
          columns{appearance.createDirectoryColumnStyle()},
          clipboard{clipboard},
          windowStates{windowStates},
          thumbnails{thumbnails},
          rootTitle{std::move(title)},
          locationKey{std::move(locationKey)},
          columnStateKey{std::move(columnStateKey)},
          columnWidths{columnWidths},
          initialDirectory{std::move(initialDirectory)},
          initialState{initialState},
          roots{std::move(roots)} {}

    void DirectoryWindow::onAttach() {
        WorkbenchWindow::onAttach();
        auto &content = getContent();
        const auto bar = content.create<ui::Box>(appearance.getDirectoryToolbarResource(), ui::Alignment::TOP);
        bar->setDrawBackground(false);
        const auto configureButton = [this](
                                         const std::shared_ptr<ui::Button> &button,
                                         const std::string &iconResource,
                                         const char *glyph,
                                         auto action) {
            const auto icon = button->create<ui::IconSVG>(
                iconResource,
                ui::Alignment::CENTER,
                appearance.iconPath(glyph).string(),
                appearance.getIconStrokeWidth());
            icon->setScale(appearance.getIconScale());
            subscribe(ui::UIEvent::OnClick, button->id, [action](const auto &) { action(); });
            return icon;
        };
        const auto addButton = [this, &bar, &configureButton](const char *glyph, auto action) {
            const auto button = bar->create<ui::Button>(
                appearance.getDirectoryButtonResource(),
                ui::Alignment::LEFTCENTER);
            configureButton(button, appearance.getQuitIconResource(), glyph, action);
        };
        addButton("arrow-left.svg", [this] { goBack(); });
        addButton("arrow-right.svg", [this] { stepHistory(1); });
        addButton("arrow-up.svg", [this] {
            if (!isVolumeList()) {
                navigate(history[historyIndex].parent_path());
            }
        });
        addButton("refresh.svg", [this] {
            refreshFailure.reset();
            refresh();
        });
        location = bar->create<ui::TextEdit>(ui::Alignment::FILL);
        status = content.create<ui::Text>(ui::Alignment::BOTTOM);
        status->setVisible(false);
        createViews(true);
        const auto areaSelectionResource = appearance.getDirectoryAreaSelectionResource();
        table->setAreaSelectionResource(areaSelectionResource);
        iconGrid->setAreaSelectionResource(areaSelectionResource);
        iconGrid->setContentHitTesting(true);
        useItemClickPreference();
        table->setHandCursorEnabled(true);
        iconGrid->setHandCursorEnabled(true);
        ui::DirectoryViews::addColumns(*table, columns);
        for (std::size_t index = 0; index < columnWidths.size(); ++index) {
            if (columnWidths[index] > 0.0f) {
                table->setColumnWidth(static_cast<int32>(index), columnWidths[index]);
            }
        }
        table->setColumnFitOrder({
            static_cast<int32>(Sort::NAME),
            static_cast<int32>(Sort::TYPE),
            static_cast<int32>(Sort::SIZE),
            static_cast<int32>(Sort::DATE),
        });
        subscribe(ui::UIEvent::OnResizeColumn, table->id, [this](const auto &) {
            for (std::size_t index = 0; index < columnWidths.size(); ++index) {
                const auto width = table->getColumnWidth(static_cast<int32>(index));
                if (std::isfinite(width) && width > 0.0f && columnWidths[index] != width) {
                    columnWidths[index] = width;
                    columnWidthsChanged = true;
                }
            }
            if (columnWidthsChanged) {
                saveState();
            }
        });
        table->sort(static_cast<int32>(sort), ui::Table::SortOrder::ASCENDING);

        subscribe(ui::UIEvent::OnSortColumn, table->id, [this](const auto &event) {
            const auto column = event.payload.column;
            if (column != ui::Table::NO_COLUMN && column == table->getSortedColumn() &&
                event.payload.order == static_cast<int32>(table->getSortOrder())) {
                const auto order = event.payload.order == static_cast<int32>(ui::Table::SortOrder::DESCENDING);
                if (sort != static_cast<Sort>(column) || descending != order) {
                    sort = static_cast<Sort>(column);
                    descending = order;
                    if (!isVolumeList()) {
                        ui::DirectoryViews::saveSort(history[historyIndex], {column, order});
                    }
                    presentEntries(selectedPaths());
                    saveState();
                }
            }
        });
        const auto connectView = [this](const ui::Widget &widget) {
            subscribe(ui::UIEvent::OnClickItem, widget.id, [this](const auto &event) {
                if (event.payload.item && activatesOnItemClick(event.payload.doubleClick)) {
                    const auto command = Keymap::instance().matchClick(
                        ShortcutContext::FILE_SELECTION,
                        event.payload.modifiers);
                    activate(
                        event.payload.item->template getUserData<std::filesystem::path>(),
                        command == ShortcutCommand::OPEN_IN_CURRENT_WINDOW ? Activation::OPEN : Activation::ITEM_CLICK);
                }
            });
            subscribe(ui::UIEvent::OnMouseDown, widget.id, [this](const auto &event) {
                if (event.payload.button == MouseButton::right) {
                    showMenu(event.payload.x, event.payload.y);
                }
            });
        };
        connectView(*table);
        connectView(*iconGrid);
        subscriptions.subscribe(MainLoop::PROCESS, [this](const auto &) {
            if (watcher) {
                if (const auto batch = watcher->takeChanges()) {
                    for (const auto &change : batch->changes) {
                        if (change.kinds & DirectoryWatcher::REMOVED) {
                            const auto path = std::filesystem::u8path(batch->root) /
                                              std::filesystem::u8path(change.path);
                            if (supportsThumbnail(path)) {
                                thumbnails.clean(path);
                            }
                        }
                    }
                    refresh();
                }
            }
            if (!isListView() && isVisible()) {
                iconGrid->refreshVisibleImages();
            }
        });

        subscribe(ui::FloatingWindow::OnGeometryCommitted, id, [this](const auto &) { saveState(); });

        const auto start = initialDirectory.value_or(roots.size() == 1 ? roots.front() : std::filesystem::path{});
        if (!start.empty()) {
            navigate(start);
        }
        if (history.empty()) {
            history.emplace_back();
            showCurrentLocation();
        }
    }

    void DirectoryWindow::onDetach() {
        subscriptions.clear();
        watcher.reset();
        status.reset();
        location.reset();
        WorkbenchWindow::onDetach();
    }

    void DirectoryWindow::watchDirectory() {
        watcher.reset();
        if (!isVolumeList() && isVolumeAvailable()) {
            try {
                watcher = std::make_unique<DirectoryWatcher>(
                    history[historyIndex],
                    DirectoryWatcher::Options{.recursive = false});
                watcher->start();
            } catch (const std::exception &) {
                watcher.reset();
            }
        }
    }

    std::optional<std::filesystem::path> DirectoryWindow::getCurrentDirectory() const {
        if (history.empty()) {
            return {};
        }
        return history[historyIndex];
    }

    WindowStateKey DirectoryWindow::currentStateKey() const {
        if (isVolumeList()) {
            return locationKey;
        }
        return WindowStateStore::directoryKey(history[historyIndex]);
    }

    WindowStateKey DirectoryWindow::nativeGeometryKey(const WindowStateKey &key) {
        return {"native_" + key.kind, key.key};
    }

    std::optional<Rect> DirectoryWindow::getNativeRect() const {
        if (!usesNativeFrame() || !isAttached() || getNativeWindow().isMaximized()) {
            return std::nullopt;
        }
        const auto size = getNativeWindow().getClientSize();
        const auto position = getNativeWindow().getNormalPosition();
        return Rect{
            static_cast<float>(position ? position->x : 0),
            static_cast<float>(position ? position->y : 0),
            static_cast<float>(size.width),
            static_cast<float>(size.height),
        };
    }

    const std::array<
        float,
        4> &
    DirectoryWindow::getColumnWidths() const {
        return columnWidths;
    }

    void DirectoryWindow::saveState() {
        if (columnWidthsChanged &&
            windowStates.save(columnStateKey, {.rect = getRect(), .directoryColumnWidths = columnWidths})) {
            columnWidthsChanged = false;
        }
        if (history.empty()) {
            return;
        }
        const auto stateKey = currentStateKey();
        if (const auto nativeRect = getNativeRect()) {
            const auto key = nativeGeometryKey(stateKey);
            if ((nativeRect != lastNativeRect || !windowStates.load(key)) &&
                windowStates.save(
                    key,
                    {.rect = *nativeRect, .selection = getNativeWindow().getNormalPosition() ? "positioned" : ""})) {
                lastNativeRect = nativeRect;
            }
        }

        const auto rect = getRect();
        const auto listView = isListView();
        const auto zoom = getZoom();
        const auto showHiddenFiles = showsHiddenFiles();
        const auto scrollPosition = getScrollPosition();
        const auto sortColumn = static_cast<int>(sort);
        const auto geometryChanged = rect != lastSavedWindowRect;
        if (savedState && !geometryChanged && savedState->listView == listView && savedState->zoom == zoom &&
            savedState->showHiddenFiles == showHiddenFiles && savedState->scrollPosition == scrollPosition &&
            savedState->sortColumn == sortColumn && savedState->sortDescending == descending) {
            return;
        }
        const WindowState state{
            .rect = savedState && !geometryChanged ? savedState->rect : rect,
            .listView = listView,
            .zoom = zoom,
            .showHiddenFiles = showHiddenFiles,
            .scrollPosition = scrollPosition,
            .sortColumn = sortColumn,
            .sortDescending = descending,
        };
        if (windowStates.save(stateKey, state)) {
            savedState = state;
            lastSavedWindowRect = rect;
        }
    }

    void DirectoryWindow::showCurrentLocation() {
        const auto &current = history[historyIndex];
        const auto stateKey = currentStateKey();
        location->setText(isVolumeList() ? std::string{} : fileDisplayName(current));
        if (isVolumeList() ||
            (roots.size() == 1 && stateKey.key == WindowStateStore::directoryKey(roots.front()).key)) {
            setTitle(rootTitle);
        } else {
            const auto name = current.filename();
            setTitle(fileDisplayName(name.empty() ? current : name));
        }
        clearView();
        lastSavedWindowRect = getRect();
        lastNativeRect = getNativeRect();
        savedState = windowStates.load(stateKey);
        const auto state = initialState.value_or(
            savedState.value_or(WindowState{.showHiddenFiles = showsHiddenFiles()}));
        initialState.reset();
        const auto fallback = ui::DirectorySort{
            .column = std::clamp(state.sortColumn, static_cast<int>(Sort::NAME), static_cast<int>(Sort::DATE)),
            .descending = state.sortDescending,
        };
        if (!isVolumeList() && fallback != ui::DirectorySort{} &&
            !ui::DirectoryViews::loadSort(history[historyIndex])) {
            ui::DirectoryViews::saveSort(history[historyIndex], fallback);
        }
        sort = static_cast<Sort>(fallback.column);
        descending = fallback.descending;
        table->sort(
            static_cast<int32>(sort),
            descending ? ui::Table::SortOrder::DESCENDING : ui::Table::SortOrder::ASCENDING);
        setZoom(state.zoom);
        setListView(state.listView);
        setShowHiddenFiles(state.showHiddenFiles);
        watchDirectory();
        refresh();
        setScrollPosition(state.scrollPosition);
    }

    void DirectoryWindow::navigate(const std::filesystem::path &path) {
        if (path.empty()) {
            return;
        }
        std::error_code error;
        auto target = std::filesystem::absolute(path, error).lexically_normal();
        if (error || !std::filesystem::is_directory(target, error)) {
            const auto title = _T("etabli_directory_failed");
            showError(title, error ? error.message() : fileDisplayName(path));
            return;
        }
        refreshFailure.reset();
        if (!history.empty() && target == history[historyIndex]) {
            refresh();
            return;
        }
        saveState();
        clearNameFilter();
        history.resize(history.empty() ? 0 : historyIndex + 1);
        history.push_back(std::move(target));
        historyIndex = history.size() - 1;
        showCurrentLocation();
    }

    void DirectoryWindow::stepHistory(int direction) {
        if (history.empty() || (direction < 0 && historyIndex == 0) ||
            (direction > 0 && historyIndex + 1 == history.size())) {
            return;
        }
        saveState();
        historyIndex = direction < 0 ? historyIndex - 1 : historyIndex + 1;
        refreshFailure.reset();
        showCurrentLocation();
    }

    void DirectoryWindow::goBack() {
        if (historyIndex > 0) {
            stepHistory(-1);
            return;
        }
        if (!isVolumeList()) {
            const auto &current = history[historyIndex];
            const auto parent = current.parent_path();
            if (!parent.empty() && parent != current) {
                openDirectoryWindow(parent);
            }
        }
    }

    void DirectoryWindow::openDirectoryWindow(const std::filesystem::path &path) {
        const auto key = WindowStateStore::directoryKey(path);
        const auto name = path.filename();
        ctx().events.push(
            OPEN_DIRECTORY,
            DirectoryRequest{
                "directory/" + key.key,
                fileDisplayName(name.empty() ? path : name),
                {path},
                std::nullopt,
                WindowState{getRect(), isListView(), getZoom(), showsHiddenFiles()},
                getNativeWindow().getClientSize(),
                getNativeWindow().id,
            });
    }

    void DirectoryWindow::activate(
        const std::filesystem::path &path,
        Activation activation) {
        if (path.empty()) {
            return;
        }
        try {
            if (std::filesystem::is_directory(path)) {
                if (activation == Activation::ITEM_CLICK) {
                    openDirectoryWindow(path);
                } else {
                    navigate(path);
                }
            } else {
                ctx().events.push(SHOW_WAIT_CURSOR);
                openFile(path);
            }
        } catch (const std::exception &error) {
            showError(_T("etabli_directory_failed"), error.what());
        }
    }

    void DirectoryWindow::setAvailableVolumeRoots(std::vector<std::filesystem::path> paths) {
        if (availableVolumeRoots && *availableVolumeRoots == paths) {
            return;
        }
        const auto wasAvailable = isVolumeAvailable();
        availableVolumeRoots = std::move(paths);
        if (isVolumeList() || wasAvailable != isVolumeAvailable()) {
            watchDirectory();
            refresh();
        }
    }

    bool DirectoryWindow::isVolumeAvailable() const {
        return !availableVolumeRoots ||
               (!availableVolumeRoots->empty() &&
                (isVolumeList() || std::ranges::any_of(*availableVolumeRoots, [&](const auto &root) {
                     const auto relative = history[historyIndex].lexically_relative(root);
                     return !relative.empty() && *relative.begin() != "..";
                 })));
    }

    void DirectoryWindow::refresh() {
        const auto selected = selectedPaths();
        directoryEntries.clear();
        std::error_code error;
        if (!isVolumeAvailable()) {
            presentEntries({});
            showRefreshError(_T("etabli_volume_unavailable"));
            return;
        }
        if (isVolumeList()) {
            for (const auto &root : availableVolumeRoots ? *availableVolumeRoots : roots) {
                directoryEntries.push_back({.path = root, .folder = true, .typeLabel = _T("etabli_volume")});
            }
        } else {
            if (const auto shared = ui::DirectoryViews::loadSort(history[historyIndex]);
                shared && (shared->column != static_cast<int32>(sort) || shared->descending != descending)) {
                sort = static_cast<Sort>(shared->column);
                descending = shared->descending;
                table->sort(
                    shared->column,
                    descending ? ui::Table::SortOrder::DESCENDING : ui::Table::SortOrder::ASCENDING);
            }
            for (std::filesystem::directory_iterator item{history[historyIndex], error};
                 !error && item != std::filesystem::directory_iterator{};
                 item.increment(error)) {
                if (!showsHiddenFiles() && isHidden(item->path())) {
                    continue;
                }
                std::error_code metadataError;
                ui::DirectoryEntry entry{item->path(), item->is_directory(metadataError)};
                if (entry.folder) {
                    entry.typeLabel = _T("etabli_folder");
                } else {
                    auto type = fileTypeDisplayName(entry.path);
                    if (type.empty()) {
                        const auto extension = entry.path.extension();
                        type = extension.empty() ? columns.fileLabel : fileDisplayName(extension);
                    }
                    entry.typeLabel = std::move(type);
                }
                if (item->is_regular_file(metadataError)) {
                    const auto size = item->file_size(metadataError);
                    if (!metadataError) {
                        entry.size = size;
                    }
                }
                const auto modified = item->last_write_time(metadataError);
                if (!metadataError) {
                    entry.modified = modified;
                }
                directoryEntries.push_back(std::move(entry));
            }
        }

        presentEntries(selected);
        if (error) {
            showRefreshError(error.message());
            return;
        }
        refreshFailure.reset();
        showStatus(isVolumeList() && directoryEntries.empty() ? _T("etabli_no_volumes") : "");
    }

    void DirectoryWindow::showError(
        const std::string &title,
        const std::string &message) {
        ctx().events.push(SHOW_ERROR_DIALOG, {title, message, weak_from_this()});
    }

    void DirectoryWindow::showRefreshError(const std::string &message) {
        showStatus("");
        const auto failure = std::pair{getCurrentDirectory().value_or(std::filesystem::path{}), message};
        if (refreshFailure != failure) {
            refreshFailure = failure;
            showError(_T("etabli_directory_failed"), message);
        }
    }

    void DirectoryWindow::showStatus(const std::string &message) {
        status->setText(message);
        status->setVisible(!message.empty());
    }

    void DirectoryWindow::presentEntries(const std::set<std::filesystem::path> &selected) {
        ui::DirectoryViews::sortEntries(directoryEntries, static_cast<int32>(sort), descending);
        showEntries(selected);
    }

    std::optional<std::uintmax_t> DirectoryWindow::getItemSize(int32 index) const {
        return index >= 0 && static_cast<std::size_t>(index) < entries.size() ? entries[index].size : std::nullopt;
    }

    void DirectoryWindow::onNameFilterChanged() { showEntries(selectedPaths()); }

    void DirectoryWindow::showEntries(const std::set<std::filesystem::path> &selected) {
        entries.clear();
        std::ranges::copy_if(directoryEntries, std::back_inserter(entries), [this](const auto &entry) {
            return matchesNameFilter(fileDisplayName(isVolumeList() ? entry.path : entry.path.filename()));
        });
        std::set<int32> indices;
        for (int32 index = 0; index < static_cast<int32>(entries.size()); ++index) {
            if (selected.contains(entries[index].path)) {
                indices.insert(index);
            }
        }
        if (isListView()) {
            table->setRowModel(static_cast<int32>(entries.size()), [this](int32 row, int32 column) {
                return createCell(row, column);
            });
        } else {
            std::vector<ui::IconGridItem> items;
            items.reserve(entries.size());
            for (const auto &entry : entries) {
                const auto glyph = isVolumeList() ? "etabli-disk.svg"
                                   : entry.folder ? getFolderIcon(entry.path)
                                                  : getFileIcon(entry.path);
                ui::IconGridItem item{
                    fileDisplayName(isVolumeList() ? entry.path : entry.path.filename()),
                    appearance.iconPath(glyph).string(),
                    entry.path,
                    entry.folder,
                };
                if (entry.size && entry.modified && supportsThumbnail(entry.path)) {
                    item.loadImage = [this, path = entry.path, size = *entry.size, modified = *entry.modified] {
                        return thumbnails.get(path, size, modified);
                    };
                }
                items.push_back(std::move(item));
            }
            iconGrid->setItems(std::move(items));
        }
        setSelectedIndices(std::move(indices));
    }

    void DirectoryWindow::clearView() {
        getScrollBar()->setValue(0);
        table->setRowModel(0, {});
        iconGrid->setItems({});
    }

    void DirectoryWindow::toggleView() {
        const auto selection = selectedPaths();
        setListView(!isListView());
        showEntries(selection);
        activeView().setFocus();
        saveState();
    }

    void DirectoryWindow::onZoomChanged() { saveState(); }

    void DirectoryWindow::onHiddenFilesChanged() {
        refresh();
        saveState();
    }

    std::shared_ptr<ui::Widget> DirectoryWindow::createCell(
        int32 row,
        int32 column) const {
        const auto &entry = entries[row];
        if (static_cast<Sort>(column) == Sort::NAME) {
            const auto name = std::make_shared<ui::Text>(
                fileDisplayName(isVolumeList() ? entry.path : entry.path.filename()));
            name->setUserData(entry.path);
            return name;
        }
        return ui::DirectoryViews::createDetailCell(
            column,
            static_cast<Sort>(column) == Sort::TYPE ? entry.typeLabel.value_or("") : std::string{},
            entry.size,
            entry.modified,
            columns);
    }

    std::set<std::filesystem::path> DirectoryWindow::selectedPaths() const {
        std::set<std::filesystem::path> paths;
        for (const auto index : getSelectedIndices()) {
            if (index >= 0 && static_cast<std::size_t>(index) < entries.size()) {
                paths.insert(entries[index].path);
            }
        }
        return paths;
    }

    bool DirectoryWindow::isVolumeList() const { return history.empty() || history[historyIndex].empty(); }

    void DirectoryWindow::startNameInput(std::optional<std::filesystem::path> source) {
        const auto title = source ? _T("etabli_rename") : _T("etabli_new_folder");
        const auto dialog = std::make_shared<ui::TextInputDialog>(
            title,
            std::vector<std::string>{title, _T("etabli_trash_cancel")},
            [weak = weak_from_this(), source, directory = history[historyIndex], title](
                const std::string &name) -> std::string {
                const auto window = std::static_pointer_cast<DirectoryWindow>(weak.lock());
                if (!window || !window->isAttached()) {
                    return {};
                }
                try {
                    if (source) {
                        renameFile(*source, name);
                    } else {
                        createFolder(directory, name);
                    }
                    window->refresh();
                } catch (const std::exception &error) {
                    window->showError(title, error.what());
                }
                return {};
            });
        if (source) {
            dialog->setText(fileDisplayName(source->filename()));
        }
        dialog->add(*this);
        dialog->show();
    }

    void DirectoryWindow::paste() {
        if (clipboard.sources.empty()) {
            return;
        }
        transferSelection(clipboard, history[historyIndex], true);
    }

    std::vector<std::filesystem::path> DirectoryWindow::getFileDragPaths(
        float x,
        float y) const {
        if (!isVolumeAvailable() || isVolumeList()) {
            return {};
        }
        const auto index = getItemAt(x, y);
        if (index < 0 || static_cast<std::size_t>(index) >= entries.size()) {
            return {};
        }
        if (getSelectedIndices().contains(index)) {
            const auto paths = selectedPaths();
            return {paths.begin(), paths.end()};
        }
        return {entries[index].path};
    }

    bool DirectoryWindow::dropFiles(
        const std::vector<std::filesystem::path> &sources,
        float x,
        float y,
        bool copy,
        bool perform) {
        const auto &view = isListView() ? static_cast<const ui::Widget &>(*table)
                                        : static_cast<const ui::Widget &>(*iconGrid);
        if (!isVolumeAvailable() || isVolumeList() || !view.isVisible() || !view.getRect().contains(x, y)) {
            return false;
        }
        auto directory = history[historyIndex];
        const auto index = getItemAt(x, y);
        if (index >= 0 && static_cast<std::size_t>(index) < entries.size() && entries[index].folder) {
            directory = entries[index].path;
        }
        std::error_code error;
        if (!std::filesystem::is_directory(directory, error)) {
            return false;
        }
        for (const auto &source : sources) {
            const auto status = std::filesystem::symlink_status(source, error);
            if (error || !std::filesystem::exists(status) ||
                std::filesystem::equivalent(source.parent_path(), directory, error) || error) {
                return false;
            }
            if (!std::filesystem::is_directory(status)) {
                continue;
            }
            auto parent = std::filesystem::canonical(directory, error);
            while (!error && !parent.empty()) {
                if (std::filesystem::equivalent(source, parent, error) || error) {
                    return false;
                }
                auto next = parent.parent_path();
                if (next == parent) {
                    break;
                }
                parent = std::move(next);
            }
            if (error) {
                return false;
            }
        }
        if (perform) {
            transferSelection({sources, !copy}, directory, false);
        }
        return true;
    }

    void DirectoryWindow::transferSelection(
        FileClipboard contents,
        const std::filesystem::path &directory,
        bool fromClipboard) {
        std::set<std::filesystem::path> conflicts;
        std::string message = _T("etabli_paste_replace_question");
        constexpr std::size_t previewLimit = 5;
        for (const auto &source : contents.sources) {
            std::error_code error;
            const auto target = directory / source.filename();
            if (std::filesystem::exists(std::filesystem::symlink_status(target, error)) &&
                conflicts.insert(source).second && conflicts.size() <= previewLimit) {
                auto name = fileDisplayName(source.filename());
                std::replace(name.begin(), name.end(), '\n', ' ');
                std::replace(name.begin(), name.end(), '\r', ' ');
                message += '\n';
                message += name;
            }
        }
        if (conflicts.empty()) {
            paste(contents, directory, conflicts, false, fromClipboard);
            return;
        }
        if (conflicts.size() > previewLimit) {
            message += "\n...";
        }
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            _T("etabli_paste"),
            message,
            std::vector<std::string>{_T("etabli_paste_replace"), _T("etabli_paste_skip_conflicts")});
        dialog->setCloseButtonVisible(true);
        dialog->setOnClose(
            [self = weak_from_this(), dialog = std::weak_ptr{dialog}, contents, directory, conflicts, fromClipboard](
                int32 button) {
                if (const auto confirmation = dialog.lock()) {
                    confirmation->close();
                }
                if (const auto owner = self.lock(); owner && owner->isAttached()) {
                    static_cast<DirectoryWindow &>(*owner).paste(
                        contents,
                        directory,
                        conflicts,
                        button == ui::ConfirmDialog::BUTTON_CONFIRM,
                        fromClipboard);
                }
            });
        dialog->add(static_cast<const ui::Window &>(*this));
        dialog->getDialog().setDefaultButton(1);
        dialog->show();
    }

    void DirectoryWindow::paste(
        const FileClipboard &contents,
        const std::filesystem::path &directory,
        const std::set<std::filesystem::path> &conflicts,
        bool replace,
        bool fromClipboard) {
        if (fromClipboard && (!isVolumeAvailable() || isVolumeList() || history[historyIndex] != directory ||
                              clipboard.sources != contents.sources || clipboard.move != contents.move)) {
            return;
        }
        std::string failure;
        for (const auto &source : contents.sources) {
            const auto conflict = conflicts.contains(source);
            if (conflict && !replace) {
                continue;
            }
            try {
                transferFile(source, directory, contents.move, conflict);
                if (fromClipboard && contents.move) {
                    std::erase(clipboard.sources, source);
                }
            } catch (const std::exception &error) {
                if (!failure.empty()) {
                    failure += '\n';
                }
                failure += error.what();
            }
        }
        refresh();
        if (!failure.empty()) {
            showError(_T("etabli_transfer_failed"), failure);
        }
    }

    void DirectoryWindow::runAction(Action action) {
        if (!isVolumeAvailable()) {
            return;
        }
        const auto paths = selectedPaths();
        if (action == Action::OPEN) {
            if (paths.size() == 1) {
                activate(*paths.begin());
            }
            return;
        }
        if (isVolumeList() || (paths.empty() && action != Action::NEW_FOLDER && action != Action::PASTE)) {
            return;
        }

        std::string failure;
        const auto attempt = [&failure](auto operation) {
            try {
                operation();
                return true;
            } catch (const std::exception &error) {
                failure = error.what();
                return false;
            }
        };

        switch (action) {
        case Action::DESKTOP_SHORTCUT:
            ctx().events.push(CREATE_DESKTOP_SHORTCUTS, {{}, std::nullopt, {paths.begin(), paths.end()}});
            break;
        case Action::NEW_FOLDER:
            startNameInput(std::nullopt);
            break;
        case Action::RENAME:
            if (paths.size() == 1) {
                startNameInput(*paths.begin());
            }
            break;
        case Action::COPY:
        case Action::CUT: {
            clipboard = {{paths.begin(), paths.end()}, action == Action::CUT};
            if (action == Action::COPY) {
                attempt([&] {
                    std::string text;
                    for (auto path = paths.begin(); path != paths.end(); ++path) {
                        if (path != paths.begin()) {
                            text += '\n';
                        }
                        text += fileDisplayName(*path);
                    }
                    getNativeWindow().setClipboardText(std::move(text));
                });
            }
            break;
        }
        case Action::PASTE:
            paste();
            break;
        case Action::TRASH:
            for (const auto &path : paths) {
                attempt([&] { trashFile(path); });
            }
            refresh();
            break;
        default:
            break;
        }
        if (!failure.empty()) {
            showError(_T("etabli_directory_failed"), failure);
        }
    }

    void DirectoryWindow::showMenu(
        float x,
        float y) {
        std::vector<std::pair<Action, std::string>> actions;
        const auto count = getSelectedIndices().size();
        std::optional<std::filesystem::path> file;
        std::vector<FileApplication> applications;
        if (count == 1 && !isVolumeList()) {
            const auto paths = selectedPaths();
            if (!paths.empty()) {
                const auto &path = *paths.begin();
                std::error_code statusError;
                if (std::filesystem::is_regular_file(path, statusError)) {
                    file = path;
                    try {
                        applications = listFileApplications(path);
                        std::ranges::stable_sort(applications, {}, &FileApplication::label);
                    } catch (const std::exception &error) {
                        ctx().events.push(TOOL_LAUNCH_FAILED, {fileDisplayName(path.filename()), error.what()});
                    }
                }
            }
        }
        if (count == 1) {
            actions.emplace_back(Action::OPEN, _T("etabli_open"));
        }
        if (!isVolumeList()) {
            actions.emplace_back(Action::NEW_FOLDER, _T("etabli_new_folder"));
            if (count == 1) {
                actions.emplace_back(Action::RENAME, _T("etabli_rename"));
            }
            if (count > 0) {
                actions.emplace_back(Action::DESKTOP_SHORTCUT, _T("etabli_show_on_desktop"));
                actions.emplace_back(Action::COPY, _T("etabli_copy"));
                actions.emplace_back(Action::CUT, _T("etabli_cut"));
                actions.emplace_back(Action::TRASH, _T("etabli_trash"));
            }
            if (!clipboard.sources.empty()) {
                actions.emplace_back(Action::PASTE, _T("etabli_paste"));
            }
        }
        if (actions.empty()) {
            return;
        }
        const auto origin = getRect();
        getNativeWindow().addUiWindow(
            std::make_shared<ui::PopupMenu>(
                Rect{origin.x + x, origin.y + y, 0, 0},
                [self = weak_from_this(), actions, file, applications = std::move(applications)](ui::MenuBox &menu) {
                    for (const auto &[action, label] : actions) {
                        menu.addItem(label);
                        if (!file || action != Action::OPEN) {
                            continue;
                        }
                        const auto submenu = menu.getParent()->create<ui::MenuBox>(ui::Alignment::NONE);
                        for (const auto &application : applications) {
                            submenu->addItem(application.label);
                        }
                        if (!applications.empty()) {
                            submenu->addSeparator();
                        }
                        const auto settingsIndex = submenu->addItem(_T("etabli_default_application"));
                        menu.addSubmenu(_T("etabli_open_with"), submenu);

                        auto &popup = menu.getWindow();
                        popup.subscribe(
                            ui::UIEvent::OnSelectItem,
                            submenu->id,
                            [&popup, self, file = *file, applications, settingsIndex](
                                const EventMessage<ui::UIEventItem> &event) {
                                if (event.payload.index == settingsIndex) {
                                    popup.close();
                                    if (const auto owner = self.lock(); owner && owner->isAttached()) {
                                        ctx().events.push(
                                            OPEN_DEFAULT_APPLICATION,
                                            {file, owner->getNativeWindow().id});
                                    }
                                    return;
                                }
                                const auto application = applications.at(event.payload.index);
                                popup.close();
                                try {
                                    ctx().events.push(SHOW_WAIT_CURSOR);
                                    application.open();
                                } catch (const std::exception &error) {
                                    ctx().events.push(TOOL_LAUNCH_FAILED, {application.label, error.what()});
                                }
                            });
                    }
                },
                [self = weak_from_this(), actions, showOpenWith = file.has_value()](int index) {
                    if (showOpenWith && index == 1) {
                        return;
                    }
                    if (const auto window = self.lock()) {
                        const auto actionIndex = showOpenWith && index > 1 ? index - 1 : index;
                        static_cast<DirectoryWindow &>(*window).runAction(actions.at(actionIndex).first);
                    }
                }));
    }

    bool DirectoryWindow::onShortcutKey(const Key &key) {
        if (hasNameFilterFocus()) {
            if (Keymap::instance().match(ShortcutContext::FILE_SELECTION, key) == ShortcutCommand::OPEN) {
                runAction(Action::OPEN);
                return true;
            }
            return WorkbenchWindow::onShortcutKey(key);
        }
        if (key.code == KeyCode::backspace && !key.modifiers.ctrl && !key.modifiers.shift && !key.modifiers.alt &&
            !key.modifiers.super && getFocusedWidget() != location) {
            goBack();
            return true;
        }
        if (WorkbenchWindow::onShortcutKey(key)) {
            return true;
        }
        const auto focus = getFocusedWidget();
        const auto context = focus.get() == &activeView() ? ShortcutContext::FILE_SELECTION : ShortcutContext::FILES;
        const auto &keymap = Keymap::instance();
        auto command = keymap.match(context, key);
        if (context == ShortcutContext::FILES && command == ShortcutCommand::NONE &&
            !dynamic_cast<ui::TextEdit *>(focus.get())) {
            const auto selectionCommand = keymap.match(ShortcutContext::FILE_SELECTION, key);
            if (selectionCommand == ShortcutCommand::COPY || selectionCommand == ShortcutCommand::CUT ||
                selectionCommand == ShortcutCommand::PASTE) {
                command = selectionCommand;
            }
        }
        switch (command) {
        case ShortcutCommand::BACK:
            goBack();
            return true;
        case ShortcutCommand::FORWARD:
            stepHistory(1);
            return true;
        case ShortcutCommand::PARENT:
            if (!isVolumeList()) {
                navigate(history[historyIndex].parent_path());
            }
            return true;
        case ShortcutCommand::REFRESH:
            refresh();
            return true;
        case ShortcutCommand::TOGGLE_HIDDEN_FILES:
            setShowHiddenFiles(!showsHiddenFiles());
            onHiddenFilesChanged();
            return true;
        case ShortcutCommand::OPEN:
            runAction(Action::OPEN);
            return true;
        case ShortcutCommand::COPY:
            runAction(Action::COPY);
            return true;
        case ShortcutCommand::CUT:
            runAction(Action::CUT);
            return true;
        case ShortcutCommand::PASTE:
            runAction(Action::PASTE);
            return true;
        case ShortcutCommand::NEW_FOLDER:
            runAction(Action::NEW_FOLDER);
            return true;
        case ShortcutCommand::RENAME:
            runAction(Action::RENAME);
            return true;
        case ShortcutCommand::TRASH:
            runAction(Action::TRASH);
            return true;
        default:
            return false;
        }
    }

    bool DirectoryWindow::handleInputShortcut(const Key &key) {
        const auto focus = getFocusedWidget();
        if (focus && focus == location &&
            Keymap::instance().match(ShortcutContext::LOCATION_INPUT, key) == ShortcutCommand::CONFIRM_LOCATION) {
            const auto text = location->getText();
            const auto base = history.empty() ? std::filesystem::path{} : history[historyIndex];
            navigate(base / std::filesystem::path{std::u8string{text.begin(), text.end()}});
            activeView().setFocus();
            return true;
        }
        return false;
    }
}
