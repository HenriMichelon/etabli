module etabli.app.directory_window;

import std;
import etabli.app.file_operations;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.directory_watcher;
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
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.grid;
import etabli.ui.icon_grid;
import etabli.ui.icon_svg;
import etabli.ui.menu;
import etabli.ui.panel;
import etabli.ui.ruler_popup;
import etabli.ui.scroll_bar;
import etabli.ui.value_select;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.resources.font;
import etabli.ui.table;
import etabli.types;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    DirectoryWindow::DirectoryWindow(
        std::string title,
        std::vector<std::filesystem::path> roots,
        Rect workspace,
        Rect initialRect,
        const theme::Theme &appearance,
        FileClipboard &clipboard,
        const WindowStateStore &windowStates,
        WindowStateKey locationKey,
        std::optional<std::filesystem::path> initialDirectory,
        std::optional<WindowState> initialState)
        : FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = std::move(title),
                  .initialRect = initialRect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getDirectoryMinimumWidth(),
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance.createWorkbenchWindowStyle(getResourceDirectory() / "icons")},
          appearance{appearance},
          clipboard{clipboard},
          windowStates{windowStates},
          locationKey{std::move(locationKey)},
          initialDirectory{std::move(initialDirectory)},
          initialState{initialState},
          roots{std::move(roots)} {}

    void DirectoryWindow::onAttach() {
        FloatingWindow::onAttach();
        auto &content = getContent();
        content.skipInvisibleChildren(true);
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
                (getResourceDirectory() / "icons" / glyph).string(),
                appearance.getIconStrokeWidth());
            icon->setScale(appearance.getIconScale());
            subscribe(ui::UIEvent::OnClick, button->id, [action](const auto &) { action(); });
            subscribe(ui::UIEvent::OnKeyDown, button->id, [action](const auto &event) {
                if (event.payload.key == KeyCode::enter || event.payload.key == KeyCode::keypadEnter) {
                    action();
                }
            });
            return icon;
        };
        const auto addButton = [this, &bar, &configureButton](const char *glyph, auto action) {
            const auto button = bar->create<ui::Button>(
                appearance.getDirectoryButtonResource(),
                ui::Alignment::LEFTCENTER);
            configureButton(button, appearance.getQuitIconResource(), glyph, action);
        };
        addButton("arrow-left.svg", [this] { stepHistory(-1); });
        addButton("arrow-right.svg", [this] { stepHistory(1); });
        addButton("arrow-up.svg", [this] {
            if (!isVolumeList()) {
                navigate(history[historyIndex].parent_path());
            }
        });
        addButton("refresh.svg", [this] { refresh(); });
        addButton("plus.svg", [this] { runAction(Action::NEW_FOLDER); });
        zoomButton = std::make_shared<ui::Button>();
        addTitleAction(zoomButton, appearance.getTitleActionButtonResource());
        viewButton = std::make_shared<ui::Button>();
        addTitleAction(viewButton, appearance.getTitleActionButtonResource());
        viewGlyph = configureButton(viewButton, appearance.getTitleActionIconResource(), "view-list.svg", [this] {
            toggleView();
        });
        viewButton->setName(_T("etabli_show_list"));
        location = bar->create<ui::TextEdit>(ui::Alignment::FILL);
        nameInput = content.create<ui::TextEdit>(appearance.getDirectoryInputResource(), ui::Alignment::TOP);
        nameInput->setVisible(false);
        status = content.create<ui::Text>(ui::Alignment::BOTTOM);
        status->setVisible(false);
        table = content.create<ui::Table>(
            ui::Alignment::FILL,
            appearance.getDirectorySelectionResource(),
            getScrollBar());
        table->setFont(appearance.getListFont());
        table->getGrid()->setDrawBackground(false);
        table->addColumn(_T("etabli_column_name"));
        const auto widths = appearance.getDirectoryColumnWidths();
        table->addColumn(_T("etabli_column_type"), widths.type);
        table->addColumn(_T("etabli_column_size"), widths.size);
        table->addColumn(_T("etabli_column_date"), widths.date);
        table->sort(static_cast<int32>(sort), ui::Table::SortOrder::ASCENDING);

        subscribe(ui::UIEvent::OnSortColumn, table->id, [this](const auto &event) {
            const auto column = event.payload.column;
            if (column != ui::Table::NO_COLUMN) {
                const auto order = event.payload.order == static_cast<int32>(ui::Table::SortOrder::DESCENDING);
                if (sort != static_cast<Sort>(column) || descending != order) {
                    sort = static_cast<Sort>(column);
                    descending = order;
                    presentEntries(selectedPath());
                }
            }
        });
        zoomButton->setName(_T("etabli_zoom"));
        const auto zoomGlyph = zoomButton->create<ui::IconSVG>(
            appearance.getTitleActionIconResource(),
            ui::Alignment::CENTER,
            (getResourceDirectory() / "icons" / "zoom.svg").string(),
            0.0f);
        zoomGlyph->setScale(appearance.getIconScale());
        subscribe(ui::UIEvent::OnClick, zoomButton->id, [this](const auto &) { toggleZoomPopup(); });
        subscribe(ui::UIEvent::OnKeyDown, zoomButton->id, [this](const auto &event) {
            if (event.payload.key == KeyCode::enter || event.payload.key == KeyCode::keypadEnter) {
                toggleZoomPopup();
            }
        });
        iconGrid = content.create<ui::IconGrid>(
            ui::Alignment::FILL,
            appearance.createWorkbenchIconGridStyle(),
            getScrollBar());
        table->setVisible(false);

        const auto connectView = [this](const ui::Widget &widget) {
            subscribe(ui::UIEvent::OnDoubleClickItem, widget.id, [this](const auto &event) {
                if (event.payload.item) {
                    activate(event.payload.item->template getUserData<std::filesystem::path>());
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
            if (watcher && watcher->takeChanges()) {
                refresh();
            }
        });

        subscribe(ui::FloatingWindow::OnGeometryCommitted, id, [this](const auto &) { saveState(); });

        const auto start = initialDirectory.value_or(roots.size() == 1 ? roots.front() : std::filesystem::path{});
        if (!start.empty()) {
            navigate(start);
        } else {
            history.emplace_back();
            showCurrentLocation();
        }
    }

    void DirectoryWindow::onDetach() {
        subscriptions.clear();
        watcher.reset();
        closeZoomPopup();
        zoomButton.reset();
        viewButton.reset();
        viewGlyph.reset();
        iconGrid.reset();
        table.reset();
        status.reset();
        nameInput.reset();
        location.reset();
        FloatingWindow::onDetach();
    }

    void DirectoryWindow::watchDirectory() {
        watcher.reset();
        if (!isVolumeList()) {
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

    void DirectoryWindow::saveState() {
        if (history.empty()) {
            return;
        }
        const auto rect = getRect();
        const auto listView = view == View::LIST;
        const auto geometryChanged = rect != lastSavedWindowRect;
        if (savedState && !geometryChanged && savedState->listView == listView && savedState->zoom == zoom) {
            return;
        }
        const WindowState state{savedState && !geometryChanged ? savedState->rect : rect, listView, zoom};
        if (windowStates.save(currentStateKey(), state)) {
            savedState = state;
            lastSavedWindowRect = rect;
        }
    }

    void DirectoryWindow::showCurrentLocation() {
        location->setText(isVolumeList() ? std::string{} : fileDisplayName(history[historyIndex]));
        clearView();
        lastSavedWindowRect = getRect();
        savedState = windowStates.load(currentStateKey());
        const auto state = initialState.value_or(savedState.value_or(WindowState{}));
        initialState.reset();
        const auto listView = state.listView;
        zoom = std::clamp(
            state.zoom,
            theme::Theme::MIN_ICON_ZOOM_PERCENT / 100.0f,
            theme::Theme::MAX_ICON_ZOOM_PERCENT / 100.0f);
        applyZoom();
        setView(listView ? View::LIST : View::ICONS);
        watchDirectory();
        refresh();
    }

    void DirectoryWindow::navigate(const std::filesystem::path &path) {
        if (path.empty()) {
            return;
        }
        std::error_code error;
        auto target = std::filesystem::absolute(path, error).lexically_normal();
        if (error || !std::filesystem::is_directory(target, error)) {
            showStatus(_T("etabli_directory_failed"));
            return;
        }
        if (!history.empty() && target == history[historyIndex]) {
            refresh();
            return;
        }
        saveState();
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
        showCurrentLocation();
    }

    void DirectoryWindow::activate(const std::filesystem::path &path) {
        if (path.empty()) {
            return;
        }
        try {
            if (std::filesystem::is_directory(path)) {
                navigate(path);
            } else {
                openFile(path);
            }
        } catch (const std::exception &error) {
            showStatus(error.what());
        }
    }

    void DirectoryWindow::refresh() {
        auto selected = selectedPath();
        entries.clear();
        std::error_code error;
        if (isVolumeList()) {
            for (const auto &root : roots) {
                entries.push_back({root, true});
            }
        } else {
            for (std::filesystem::directory_iterator item{history[historyIndex], error};
                 !error && item != std::filesystem::directory_iterator{};
                 item.increment(error)) {
                std::error_code metadataError;
                DirectoryEntry entry{item->path(), item->is_directory(metadataError)};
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
                entries.push_back(std::move(entry));
            }
        }

        presentEntries(selected);
        showStatus(error ? error.message() : isVolumeList() && entries.empty() ? _T("etabli_no_volumes") : "");
    }

    void DirectoryWindow::showStatus(const std::string &message) {
        status->setText(message);
        status->setVisible(!message.empty());
    }

    void DirectoryWindow::presentEntries(const std::filesystem::path &selected) {
        std::ranges::sort(entries, [this](const auto &left, const auto &right) {
            if (left.folder != right.folder) {
                return left.folder;
            }
            auto compare = [this](const auto &a, const auto &b) { return descending ? b < a : a < b; };
            if (sort == Sort::TYPE && left.path.extension() != right.path.extension()) {
                return compare(left.path.extension(), right.path.extension());
            }
            if (sort == Sort::SIZE && left.size != right.size) {
                return compare(left.size, right.size);
            }
            if (sort == Sort::DATE && left.modified != right.modified) {
                return compare(left.modified, right.modified);
            }
            return compare(left.path, right.path);
        });
        showEntries(selected);
    }

    void DirectoryWindow::showEntries(const std::filesystem::path &selected) {
        const auto match = std::ranges::find(entries, selected, &DirectoryEntry::path);
        const auto index = match == entries.end() ? -1 : static_cast<int32>(match - entries.begin());
        if (view == View::LIST) {
            table->setRowModel(
                static_cast<int32>(entries.size()),
                [this](int32 row, int32 column) { return createCell(row, column); },
                index);
            return;
        }

        const auto icons = getResourceDirectory() / "icons";
        std::vector<ui::IconGridItem> items;
        items.reserve(entries.size());
        for (const auto &entry : entries) {
            const auto glyph = isVolumeList() ? "etabli-disk.svg"
                               : entry.folder ? "etabli-folder.svg"
                                              : "etabli-file.svg";
            items.push_back({
                fileDisplayName(isVolumeList() ? entry.path : entry.path.filename()),
                (icons / glyph).string(),
                entry.path,
            });
        }
        iconGrid->setItems(std::move(items), index);
    }

    void DirectoryWindow::clearView() {
        getScrollBar()->setValue(0);
        if (view == View::LIST) {
            table->setRowModel(0, {});
        } else {
            iconGrid->setItems({});
        }
    }

    ui::Widget &DirectoryWindow::activeView() const {
        if (view == View::LIST) {
            return *table;
        }
        return *iconGrid;
    }

    void DirectoryWindow::applyZoom() {
        iconGrid->setZoom(zoom);
        table->setFontScale(appearance.getFontScale() * zoom);
        table->setDefaultRowHeight(appearance.getLayout().statusBarHeight * zoom);
    }

    void DirectoryWindow::toggleZoomPopup() {
        if (!zoomPopup.expired()) {
            closeZoomPopup();
            return;
        }

        const auto &button = zoomButton->getRect();
        const auto &origin = getRect();
        const auto popup = std::make_shared<ui::RulerPopup>(
            Rect{origin.x + button.x, origin.y + button.y, button.width, button.height},
            appearance.getZoomRulerPopupStyle(),
            _T("etabli_zoom"),
            theme::Theme::MIN_ICON_ZOOM_PERCENT,
            theme::Theme::MAX_ICON_ZOOM_PERCENT,
            zoom * 100.0f,
            theme::Theme::ICON_ZOOM_STEP_PERCENT,
            [self = weak_from_this()](float value) {
                if (const auto owner = self.lock(); owner && owner->isAttached()) {
                    auto &window = static_cast<DirectoryWindow &>(*owner);
                    const auto factor = value / 100.0f;
                    if (window.zoom != factor) {
                        window.zoom = factor;
                        window.applyZoom();
                        window.saveState();
                    }
                }
            });
        popup->inheritStyle(*this);
        zoomPopup = popup;
        getNativeWindow().addUiWindow(popup);
    }

    void DirectoryWindow::closeZoomPopup() {
        if (const auto popup = zoomPopup.lock()) {
            popup->close();
        }
        zoomPopup.reset();
    }

    void DirectoryWindow::toggleView() {
        const auto selection = selectedPath();
        setView(view == View::LIST ? View::ICONS : View::LIST);
        showEntries(selection);
        activeView().setFocus();
        saveState();
    }

    void DirectoryWindow::setView(View newView) {
        if (newView == view) {
            return;
        }
        const auto hadFocus = getFocusedWidget().get() == &activeView();
        activeView().setVisible(false);
        view = newView;
        const auto showIcons = view == View::LIST;
        closeZoomPopup();
        viewGlyph->setSVG(
            (getResourceDirectory() / "icons" / (showIcons ? "view-icons.svg" : "view-list.svg")).string(),
            appearance.getIconStrokeWidth());
        viewButton->setName(_T(showIcons ? "etabli_show_icons" : "etabli_show_list"));
        getScrollBar()->setValue(0);
        activeView().setVisible(true);
        if (hadFocus) {
            activeView().setFocus();
        }
    }

    std::shared_ptr<ui::Widget> DirectoryWindow::createCell(
        int32 row,
        int32 column) const {
        const auto &entry = entries[row];
        switch (static_cast<Sort>(column)) {
        case Sort::NAME: {
            const auto name = std::make_shared<ui::Text>(
                fileDisplayName(isVolumeList() ? entry.path : entry.path.filename()));
            name->setUserData(entry.path);
            return name;
        }
        case Sort::TYPE: {
            const auto extension = entry.path.extension();
            return std::make_shared<ui::Text>(
                entry.folder        ? _T(isVolumeList() ? "etabli_volume" : "etabli_folder")
                : extension.empty() ? _T("etabli_file")
                                    : fileDisplayName(extension));
        }
        case Sort::SIZE:
            if (entry.size) {
                return std::make_shared<ui::Text>(std::format("{} {}", *entry.size, _T("etabli_bytes")));
            }
            break;
        case Sort::DATE:
            if (entry.modified) {
                const auto elapsed = *entry.modified - std::chrono::file_clock::now();
                const auto date = std::chrono::floor<std::chrono::minutes>(
                    std::chrono::system_clock::now() +
                    std::chrono::duration_cast<std::chrono::system_clock::duration>(elapsed));
                return std::make_shared<ui::Text>(std::format("{:%F %R}", date));
            }
            break;
        }
        return {};
    }

    std::filesystem::path DirectoryWindow::selectedPath() const {
        const auto row = view == View::LIST ? table->getSelectedRow() : iconGrid->getSelectedIndex();
        if (row >= 0 && static_cast<std::size_t>(row) < entries.size()) {
            return entries[row].path;
        }
        return {};
    }

    bool DirectoryWindow::isVolumeList() const { return history.empty() || history[historyIndex].empty(); }

    void DirectoryWindow::startNameInput(std::optional<std::filesystem::path> source) {
        renameSource = std::move(source);
        nameInput->setText(renameSource ? fileDisplayName(renameSource->filename()) : "");
        nameInput->setVisible(true);
        nameInput->setFocus();
        nameInput->selectAll();
    }

    void DirectoryWindow::submitName() {
        try {
            if (renameSource) {
                renameFile(*renameSource, nameInput->getText());
            } else {
                createFolder(history[historyIndex], nameInput->getText());
            }
            nameInput->setVisible(false);
            activeView().setFocus();
            refresh();
        } catch (const std::exception &error) {
            showStatus(error.what());
        }
    }

    void DirectoryWindow::runAction(Action action) {
        const auto path = selectedPath();
        if (action == Action::OPEN) {
            activate(path);
            return;
        }
        if (isVolumeList() || (path.empty() && action != Action::NEW_FOLDER && action != Action::PASTE)) {
            return;
        }
        try {
            switch (action) {
            case Action::NEW_FOLDER:
                startNameInput(std::nullopt);
                break;
            case Action::RENAME:
                startNameInput(path);
                break;
            case Action::COPY:
            case Action::CUT:
                clipboard = {path, action == Action::CUT};
                break;
            case Action::PASTE:
                if (!clipboard.source.empty()) {
                    transferFile(clipboard.source, history[historyIndex], clipboard.move);
                    if (clipboard.move) {
                        clipboard = {};
                    }
                    refresh();
                }
                break;
            case Action::TRASH:
                trashFile(path);
                refresh();
                break;
            default:
                break;
            }
        } catch (const std::exception &error) {
            showStatus(error.what());
        }
    }

    void DirectoryWindow::showMenu(
        float x,
        float y) {
        std::vector<std::pair<Action, std::string>> actions;
        const auto selected = !selectedPath().empty();
        if (selected) {
            actions.emplace_back(Action::OPEN, _T("etabli_open"));
        }
        if (!isVolumeList()) {
            actions.emplace_back(Action::NEW_FOLDER, _T("etabli_new_folder"));
            if (selected) {
                actions.emplace_back(Action::RENAME, _T("etabli_rename"));
                actions.emplace_back(Action::COPY, _T("etabli_copy"));
                actions.emplace_back(Action::CUT, _T("etabli_cut"));
                actions.emplace_back(Action::TRASH, _T("etabli_trash"));
            }
            if (!clipboard.source.empty()) {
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
                [actions](ui::MenuBox &menu) {
                    for (const auto &[action, label] : actions) {
                        menu.addItem(label);
                    }
                },
                [self = weak_from_this(), actions](int index) {
                    if (const auto window = self.lock()) {
                        static_cast<DirectoryWindow &>(*window).runAction(actions.at(index).first);
                    }
                }));
    }

    bool DirectoryWindow::onShortcutKey(const Key &key) {
        if (!key.modifiers.alt) {
            return false;
        }
        switch (key.code) {
        case KeyCode::left:
            stepHistory(-1);
            return true;
        case KeyCode::right:
            stepHistory(1);
            return true;
        case KeyCode::up:
            if (!isVolumeList()) {
                navigate(history[historyIndex].parent_path());
            }
            return true;
        default:
            return false;
        }
    }

    bool DirectoryWindow::onKeyDown(KeyCode key) {
        const auto focus = getFocusedWidget();
        const auto enter = key == KeyCode::enter || key == KeyCode::keypadEnter;
        if (focus == nameInput) {
            if (enter) {
                submitName();
                return true;
            }
            if (key == KeyCode::escape) {
                nameInput->setVisible(false);
                activeView().setFocus();
                return true;
            }
        }
        if (focus == location && enter) {
            const auto text = location->getText();
            const auto base = history.empty() ? std::filesystem::path{} : history[historyIndex];
            navigate(base / std::filesystem::path{std::u8string{text.begin(), text.end()}});
            activeView().setFocus();
            return true;
        }
        if (key == KeyCode::f5) {
            refresh();
            return true;
        }
        if (focus.get() == &activeView()) {
            const auto modifiers = getNativeWindow().getInputModifiers();
            if (modifiers.ctrl) {
                switch (key) {
                case KeyCode::c:
                    runAction(Action::COPY);
                    return true;
                case KeyCode::x:
                    runAction(Action::CUT);
                    return true;
                case KeyCode::v:
                    runAction(Action::PASTE);
                    return true;
                default:
                    break;
                }
            }
            if (enter) {
                runAction(Action::OPEN);
                return true;
            }
            if (key == KeyCode::insert) {
                runAction(Action::NEW_FOLDER);
                return true;
            }
            if (key == KeyCode::f2) {
                runAction(Action::RENAME);
                return true;
            }
            if (key == KeyCode::deleteKey) {
                runAction(Action::TRASH);
                return true;
            }
        }
        return FloatingWindow::onKeyDown(key);
    }
}
