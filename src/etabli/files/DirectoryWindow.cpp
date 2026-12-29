module etabli.app.directory_window;

import std;
import etabli.app.file_operations;
import etabli.app.theme;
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
import etabli.ui.icon_svg;
import etabli.ui.menu;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.tree_view;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    namespace {
        struct DirectoryEntry {
            std::filesystem::path path;
            bool folder{};
            std::uintmax_t size{};
            std::optional<std::filesystem::file_time_type> modified;
        };
    }

    DirectoryWindow::DirectoryWindow(
        std::string title,
        std::vector<std::filesystem::path> roots,
        Rect workspace,
        Rect initialRect,
        const theme::Theme &appearance,
        FileClipboard &clipboard)
        : FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = std::move(title),
                  .initialRect = initialRect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance.createCategoryWindowStyle(getResourceDirectory() / "icons")},
          appearance{appearance},
          clipboard{clipboard},
          roots{std::move(roots)} {}

    void DirectoryWindow::onAttach() {
        FloatingWindow::onAttach();
        auto &content = getContent();
        content.skipInvisibleChildren(true);
        const auto bar = content.create<ui::Box>(appearance.getDirectoryToolbarResource(), ui::Alignment::TOP);
        const auto addButton = [this, &bar](const char *glyph, auto action) {
            const auto button = bar->create<ui::Button>(
                appearance.getDirectoryButtonResource(),
                ui::Alignment::LEFTCENTER);
            const auto icon = button->create<ui::IconSVG>(
                appearance.getQuitIconResource(),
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
        location = bar->create<ui::TextEdit>(ui::Alignment::FILL);
        nameInput = content.create<ui::TextEdit>(appearance.getDirectoryInputResource(), ui::Alignment::TOP);
        nameInput->setVisible(false);
        status = content.create<ui::Text>(ui::Alignment::BOTTOM);
        tree = content.create<ui::TreeView>(ui::Alignment::FILL);
        subscribe(ui::UIEvent::OnDoubleClickItem, tree->id, [this](const auto &event) {
            if (event.payload.item) {
                activate(event.payload.item->template getUserData<std::filesystem::path>());
            }
        });
        subscribe(ui::UIEvent::OnMouseDown, tree->id, [this](const auto &event) {
            if (event.payload.button == MouseButton::right) {
                showMenu(event.payload.x, event.payload.y);
            }
        });
        subscriptions.subscribe(MainLoop::PROCESS, [this](const auto &) {
            if (watcher && watcher->takeChanges()) {
                refresh();
            }
        });

        if (roots.size() == 1) {
            navigate(roots.front());
        } else {
            history.emplace_back();
            refresh();
        }
    }

    void DirectoryWindow::onDetach() {
        subscriptions.clear();
        watcher.reset();
        tree.reset();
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

    void DirectoryWindow::navigate(const std::filesystem::path &path) {
        if (path.empty()) {
            return;
        }
        std::error_code error;
        auto target = std::filesystem::absolute(path, error).lexically_normal();
        if (error || !std::filesystem::is_directory(target, error)) {
            status->setText(_T("etabli_directory_failed"));
            return;
        }
        if (!history.empty() && target == history[historyIndex]) {
            refresh();
            return;
        }
        history.resize(history.empty() ? 0 : historyIndex + 1);
        history.push_back(std::move(target));
        historyIndex = history.size() - 1;
        location->setText(fileDisplayName(history[historyIndex]));
        watchDirectory();
        refresh();
    }

    void DirectoryWindow::stepHistory(int direction) {
        if (history.empty() || (direction < 0 && historyIndex == 0) ||
            (direction > 0 && historyIndex + 1 == history.size())) {
            return;
        }
        historyIndex = direction < 0 ? historyIndex - 1 : historyIndex + 1;
        location->setText(fileDisplayName(history[historyIndex]));
        watchDirectory();
        refresh();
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
            status->setText(error.what());
        }
    }

    void DirectoryWindow::refresh() {
        auto selected = selectedPath();
        std::vector<DirectoryEntry> entries;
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
        tree->updateItems([&] {
            tree->removeAllItems();
            for (const auto &entry : entries) {
                auto label = fileDisplayName(isVolumeList() ? entry.path : entry.path.filename());
                if (entry.folder && !isVolumeList()) {
                    label += '/';
                }
                if (!entry.folder) {
                    label += std::format("   {} {}", entry.size, _T("etabli_bytes"));
                }
                if (entry.modified) {
                    const auto elapsed = *entry.modified - std::chrono::file_clock::now();
                    const auto date = std::chrono::floor<std::chrono::minutes>(
                        std::chrono::system_clock::now() +
                        std::chrono::duration_cast<std::chrono::system_clock::duration>(elapsed));
                    label += std::format("   {:%F %R}", date);
                }
                const auto item = tree->addItem(std::make_shared<ui::Text>(label));
                item->setUserData(entry.path);
                if (entry.path == selected) {
                    tree->select(item);
                }
            }
        });
        status->setText(error ? error.message() : isVolumeList() && entries.empty() ? _T("etabli_no_volumes") : "");
    }

    std::filesystem::path DirectoryWindow::selectedPath() const {
        if (const auto item = tree->getSelectedItem()) {
            return item->getUserData<std::filesystem::path>();
        }
        return {};
    }

    bool DirectoryWindow::isVolumeList() const { return history.empty() || history[historyIndex].empty(); }

    void DirectoryWindow::changeSort(Sort order) {
        descending = sort == order && !descending;
        sort = order;
        refresh();
    }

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
            tree->setFocus();
            refresh();
        } catch (const std::exception &error) {
            status->setText(error.what());
        }
    }

    void DirectoryWindow::runAction(Action action) {
        const auto path = selectedPath();
        if (action == Action::OPEN) {
            activate(path);
            return;
        }
        if (action >= Action::NAME) {
            changeSort(static_cast<Sort>(static_cast<int>(action) - static_cast<int>(Action::NAME)));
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
            status->setText(error.what());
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
            actions.emplace_back(Action::NAME, _T("etabli_sort_name"));
            actions.emplace_back(Action::TYPE, _T("etabli_sort_type"));
            actions.emplace_back(Action::SIZE, _T("etabli_sort_size"));
            actions.emplace_back(Action::DATE, _T("etabli_sort_date"));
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
                tree->setFocus();
                return true;
            }
        }
        if (focus == location && enter) {
            const auto text = location->getText();
            const auto base = history.empty() ? std::filesystem::path{} : history[historyIndex];
            navigate(base / std::filesystem::path{std::u8string{text.begin(), text.end()}});
            tree->setFocus();
            return true;
        }
        if (key == KeyCode::f5) {
            refresh();
            return true;
        }
        if (focus == tree) {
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
