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

module etabli.edit.ui.panel.git;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.git_helper;
import etabli.edit.sources.editor_font;
import etabli.edit.ui.panel.git_file_menu;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.event_handler_manager;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.confirm_dialog;
import etabli.ui.core;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.modal_dialog;
import etabli.ui.popup;
import etabli.ui.selection;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.tooltip;
import etabli.ui.tree_view;

using namespace etabli::ui;

namespace etabli::edit {

    GitPanel::GitPanel(
        const Theme &theme,
        TooltipManager &tooltips,
        const std::filesystem::path &directory,
        OpenFile openFile)
        : theme{theme},
          tooltips{tooltips},
          projectDirectory{directory},
          openFile{std::move(openFile)} {}

    void GitPanel::eventAttach() {
        Widget::eventAttach();
        const Widgets widgets{theme};
        const auto bar = widgets.addPanelToolbar(*this, true);
        const auto button =
            [this, &bar, &widgets](const std::string &icon, const char *key, std::function<void()> action) {
                const auto value = widgets.addIconButton(*bar, icon, Alignment::LEFTCENTER);
                tooltips.add(value, _T(key), true);
                subscribe(UIEvent::OnClick, value->id, [action = std::move(action)](const auto &) { action(); });
                return value;
            };
        refreshButton = button("refresh.svg", "git_refresh", [this] { reload(); });
        selectAllButton = button("list-checks.svg", "git_select_all", [this] { selectAll(); });
        actionButtons = {
            button("plus.svg", "git_add", [this] { startAction(Action::ADD); }),
            button("git-commit-horizontal.svg", "git_commit", [this] { startAction(Action::COMMIT); }),
        };
        tagButton = button("tag.svg", "git_tags", [this] { loadTags(); });
        actionButtons[static_cast<std::size_t>(Action::PUSH)] = button("arrow-up.svg", "git_push", [this] {
            startAction(Action::PUSH);
        });
        actionButtons[static_cast<std::size_t>(Action::PULL)] = button("arrow-down.svg", "git_pull", [this] {
            startAction(Action::PULL);
        });
        actionButtons[static_cast<std::size_t>(Action::RESTORE)] = button("undo.svg", "git_restore", [this] {
            startAction(Action::RESTORE);
        });
        loading = !projectDirectory.empty();
        tree = create<TreeView>(Alignment::FILL);
        tree->setSelectionMode(SelectionMode::SINGLE);
        tree->setContextMenu([this](const auto &item, const float x, const float y) { return fileMenu(item, x, y); });
        subscribe(UIEvent::OnSelectItem, tree->id, [this](const EventMessage<UIEventItem> &event) {
            if (busy) {
                return;
            }
            if (event.payload.item) {
                if (const auto row = std::any_cast<Row>(&event.payload.item->getUserData())) {
                    activeRepository = row->repository;
                }
            }
            updateButtons();
        });
        subscribe(UIEvent::OnDoubleClickItem, tree->id, [this](const EventMessage<UIEventItem> &event) {
            if (busy || dialog || !event.payload.item) {
                return;
            }
            if (const auto row = std::any_cast<Row>(&event.payload.item->getUserData()); row && row->entry) {
                openDiff(*row);
            }
        });
        updateButtons();
    }

    void GitPanel::eventDetach() {
        ++generation;
        git.cancel();
        if (dialog) {
            std::exchange(dialog, {})->close();
        }
        busy = false;
        pending = false;
        repositories.clear();
        activeRepository = 0;
        tree.reset();
        refreshButton.reset();
        selectAllButton.reset();
        tagButton.reset();
        actionButtons.fill(nullptr);
        Widget::eventDetach();
    }

    void GitPanel::reload() {
        if (!tree) {
            return;
        }
        if (busy || dialog) {
            pending = true;
            return;
        }
        if (projectDirectory.empty()) {
            Log::info(_T("git_no_folder"));
            return;
        }
        pending = false;
        busy = true;
        updateButtons();
        git.setCommandLogging(false);
        git.discover(projectDirectory, [this](auto roots, const GitHelper::Result &result) {
            const auto activeRoot = activeRepository < repositories.size() ? repositories[activeRepository].status.root
                                                                           : std::filesystem::path{};
            auto previous = std::exchange(repositories, {});
            activeRepository = 0;
            for (auto &root : roots) {
                if (root == activeRoot) {
                    activeRepository = repositories.size();
                }
                const auto old = std::ranges::find_if(previous, [&root](const auto &repo) {
                    return repo.status.root == root;
                });
                if (old != previous.end()) {
                    repositories.push_back(std::move(*old));
                } else {
                    repositories.push_back({.status = {.root = std::move(root)}});
                }
            }
            if (repositories.empty()) {
                Log::warning(result.error.empty() ? _T("git_unavailable") : result.error);
            }
            loadStatus(0);
        });
    }

    void GitPanel::loadStatus(const std::size_t index) {
        if (index == repositories.size()) {
            if (std::exchange(loading, false) && !repositories.empty() &&
                std::ranges::all_of(repositories, &Repository::available)) {
            }
            publishFileColors();
            drawChanges();
            finish(false);
            return;
        }
        git.status(repositories[index].status.root, [this, index](auto status, const GitHelper::Result &result) {
            auto &repo = repositories[index];
            repo.status = std::move(status);
            repo.available = result.code == 0;
            if (!repo.available) {
                repo.remoteSelected = false;
                report(result);
            }
            std::erase_if(repo.selected, [&repo](const auto &path) {
                return std::ranges::none_of(repo.status.entries, [&path](const auto &entry) {
                    return entry.path == path;
                });
            });
            loadStatus(index + 1);
        });
    }

    void GitPanel::publishFileColors() const {
        GitFileColors snapshot{.root = projectDirectory};
        const auto &markers = theme.GIT_MARKERS;
        for (const auto &repo : repositories) {
            const auto directory = repo.status.root.lexically_relative(repositories.front().status.root);
            for (const auto &entry : repo.status.entries) {
                const auto path = (directory / std::filesystem::u8path(entry.path)).lexically_normal();
                if (entry.status == "??") {
                    snapshot.colors.insert_or_assign(path, markers.untracked);
                    continue;
                }
                switch (GitHelper::kind(entry.status)) {
                case GitHelper::ChangeKind::ADDED:
                    snapshot.colors.insert_or_assign(path, markers.added);
                    break;
                case GitHelper::ChangeKind::MODIFIED:
                    snapshot.colors.insert_or_assign(path, markers.modified);
                    break;
                case GitHelper::ChangeKind::DELETED:
                    snapshot.colors.insert_or_assign(path, markers.deleted);
                    break;
                case GitHelper::ChangeKind::UNKNOWN:
                    break;
                }
            }
        }
        ctx().events.pushFrom(getNativeWindow().id, GIT_FILE_COLORS_CHANGED, std::move(snapshot));
    }

    std::shared_ptr<TreeView::Item> GitPanel::addRow(
        const std::shared_ptr<TreeView::Item> &parent,
        const std::string &text,
        const bool checked,
        const bool enabled,
        std::function<void(bool)> change,
        const std::optional<Color> color) const {
        const auto content = std::make_shared<Widget>();
        content->setSize(VECTOR_2D_SCREEN_SIZE, 24.0f);
        const auto row = parent ? tree->addItem(parent, content) : tree->addItem(content);
        content->setDrawBackground(false);
        content->setPadding(theme.COMPACT_PADDING);
        const auto check = content->create<CheckBox>(Alignment::LEFTCENTER);
        const auto label = content->create<Text>(Alignment::LEFTCENTER, text);
        label->setFont(loadEditorFont());
        if (color) {
            label->setTextColor(*color);
        }
        float labelWidth, labelHeight;
        label->getSize(labelWidth, labelHeight);
        const auto checkSize = std::max(check->getRequestedHeight(), labelHeight);
        check->setSize(checkSize / check->getAspectRatio(), checkSize);
        const auto height = checkSize + 2.0f * theme.COMPACT_PADDING;
        row->setSize(row->getRequestedWidth(), height);
        content->setSize(VECTOR_2D_SCREEN_SIZE, height);
        content->resizeChildren();
        check->setState(checked ? CheckWidget::CHECK : CheckWidget::UNCHECK);
        check->setEnabled(enabled);
        check->subscribe(
            UIEvent::OnStateChange,
            check->id,
            [change = std::move(change)](const EventMessage<UIEventState> &event) {
                change(event.payload.state == CheckWidget::CHECK);
            });
        return row;
    }

    void GitPanel::drawChanges() {
        ++generation;
        tree->closeContextMenu();
        tree->updateItems([this] {
            tree->removeAllItems();
            for (std::size_t index = 0; index < repositories.size(); ++index) {
                const auto &repo = repositories[index];
                const auto &root = repo.status.root;
                const auto path = index == 0 ? root.filename()
                                             : root.lexically_relative(repositories.front().status.root);
                const auto utf8 = (path.empty() ? root : path).generic_u8string();
                std::string name{utf8.begin(), utf8.end()};
                if (!repo.status.branch.empty()) {
                    name += " · " + repo.status.branch;
                }
                if (repo.status.ahead > 0) {
                    const auto ahead = repo.status.ahead;
                    name += " · " + std::vformat(_T("git_ahead"), std::make_format_args(ahead));
                }
                const auto
                    parent = addRow({}, name, repo.remoteSelected, repo.available, [this, index](const bool checked) {
                        if (busy || !repositories[index].available) {
                            return;
                        }
                        repositories[index].remoteSelected = checked;
                        activeRepository = index;
                        updateButtons();
                    });
                parent->setUserData(Row{index, std::nullopt});
                for (std::size_t entryIndex = 0; entryIndex < repo.status.entries.size(); ++entryIndex) {
                    const auto &entry = repo.status.entries[entryIndex];
                    std::optional<Color> color;
                    if (entry.status == "??") {
                        color = theme.GIT_PANEL_COLORS.untracked;
                    } else {
                        switch (GitHelper::kind(entry.status)) {
                        case GitHelper::ChangeKind::DELETED:
                            color = theme.GIT_PANEL_COLORS.deleted;
                            break;
                        case GitHelper::ChangeKind::MODIFIED:
                            color = theme.GIT_PANEL_COLORS.modified;
                            break;
                        case GitHelper::ChangeKind::ADDED:
                            color = theme.GIT_PANEL_COLORS.added;
                            break;
                        case GitHelper::ChangeKind::UNKNOWN:
                            break;
                        }
                    }
                    const auto row = addRow(
                        parent,
                        entry.label,
                        repo.selected.contains(entry.path),
                        true,
                        [this, index, path = entry.path](const bool checked) {
                            if (busy) {
                                return;
                            }
                            auto &selected = repositories[index].selected;
                            if (checked) {
                                selected.insert(path);
                            } else {
                                selected.erase(path);
                            }
                            activeRepository = index;
                            updateButtons();
                        },
                        color);
                    row->setUserData(Row{index, entryIndex});
                }
            }
        });
        tree->expandAll();
        updateButtons();
    }

    std::vector<GitHelper::Entry> GitPanel::selectedEntries(const Action action) const {
        std::vector<GitHelper::Entry> result;
        if (activeRepository >= repositories.size()) {
            return result;
        }
        const auto &repo = repositories[activeRepository];
        if (!repo.available) {
            return result;
        }
        for (const auto &entry : repo.status.entries) {
            if (repo.selected.contains(entry.path) && GitHelper::canAct(action, entry)) {
                result.push_back(entry);
            }
        }
        return result;
    }

    void GitPanel::updateButtons() {
        if (!tree) {
            return;
        }
        const auto ready = !busy && !dialog;
        tree->setEnabled(ready);
        refreshButton->setEnabled(ready);
        tagButton->setEnabled(ready && selectedTagRepository().has_value());
        selectAllButton->setEnabled(
            ready && activeRepository < repositories.size() && !repositories[activeRepository].status.entries.empty());
        for (const auto action : {Action::ADD, Action::COMMIT, Action::RESTORE}) {
            actionButtons[static_cast<std::size_t>(action)]->setEnabled(ready && !selectedEntries(action).empty());
        }
        const auto remote = ready && std::ranges::any_of(repositories, [](const auto &repo) {
                                return repo.available && repo.remoteSelected;
                            });
        actionButtons[static_cast<std::size_t>(Action::PULL)]->setEnabled(remote);
        actionButtons[static_cast<std::size_t>(Action::PUSH)]->setEnabled(remote);
    }

    void GitPanel::selectAll() {
        if (busy || dialog || activeRepository >= repositories.size()) {
            return;
        }
        auto &repo = repositories[activeRepository];
        if (repo.selected.size() == repo.status.entries.size()) {
            repo.selected.clear();
        } else {
            for (const auto &entry : repo.status.entries) {
                repo.selected.insert(entry.path);
            }
        }
        drawChanges();
    }

    void GitPanel::startAction(const Action action) {
        if (busy || dialog) {
            return;
        }
        if (action == Action::PULL || action == Action::PUSH) {
            busy = true;
            updateButtons();
            runRemote(action, 0);
            return;
        }
        auto entries = selectedEntries(action);
        if (entries.empty()) {
            return;
        }
        if (action == Action::COMMIT) {
            commitDialog(std::move(entries));
        } else if (action == Action::RESTORE) {
            restoreDialog(std::move(entries));
        } else {
            runAction(action, std::move(entries));
        }
    }

    void GitPanel::runAction(
        const Action action,
        const std::vector<GitHelper::Entry> &entries,
        std::string message) {
        if (activeRepository >= repositories.size()) {
            return;
        }
        busy = true;
        updateButtons();
        const auto index = activeRepository;
        git.setCommandLogging(true);
        git.act(
            repositories[index].status.root,
            action,
            entries,
            message,
            [this, index, action](const GitHelper::Result &result) {
                if (result.code == 0 && action == Action::COMMIT) {
                    repositories[index].remoteSelected = true;
                }
                report(result, true);
                finish(true);
            });
    }

    void GitPanel::runRemote(
        const Action action,
        std::size_t index) {
        while (index < repositories.size() && (!repositories[index].available || !repositories[index].remoteSelected)) {
            ++index;
        }
        if (index == repositories.size()) {
            finish(true);
            return;
        }
        git.setCommandLogging(true);
        git.act(repositories[index].status.root, action, {}, {}, [this, index, action](const auto &result) {
            report(result, true);
            runRemote(action, index + 1);
        });
    }

    void GitPanel::finish(const bool refresh) {
        busy = false;
        updateButtons();
        if (refresh || pending) {
            reload();
        }
    }

    void GitPanel::report(
        const GitHelper::Result &result,
        const bool reportSuccess) const {
        if (result.code == 0 && !reportSuccess) {
            return;
        }
        const auto ok = result.code == 0;
        auto details = result.output + result.error;
        details.resize(std::min<std::size_t>(details.size(), 4096));
        const auto message = details.empty()
                                 ? _T(ok ? "git_action_succeeded" : "git_action_failed")
                                 : std::vformat(
                                       _T(ok ? "git_action_succeeded_details" : "git_action_failed_details"),
                                       std::make_format_args(details));
        if (ok) {
            Log::info(message);
        } else {
            Log::error(message);
        }
    }

    void GitPanel::showDialog(const std::shared_ptr<ModalDialog> &value) {
        dialog = value;
        updateButtons();
        value->show();
    }

    void GitPanel::closeDialog() {
        if (dialog) {
            std::exchange(dialog, {})->close();
        }
        updateButtons();
    }

    std::optional<std::size_t> GitPanel::selectedTagRepository() const {
        const auto item = tree->getSelectedItem();
        const auto row = item ? std::any_cast<Row>(&item->getUserData()) : nullptr;
        if (row && !row->entry && row->repository < repositories.size() && repositories[row->repository].available) {
            return row->repository;
        }
        return std::nullopt;
    }

    void GitPanel::loadTags() {
        if (busy || dialog || !tree) {
            return;
        }
        const auto selected = selectedTagRepository();
        if (!selected) {
            return;
        }
        const auto root = repositories[*selected].status.root;
        busy = true;
        updateButtons();
        git.setCommandLogging(false);
        git.listTags(root, [this, root](const GitHelper::Result &result) {
            if (result.code != 0) {
                report(result);
                finish(false);
                return;
            }
            busy = false;
            tagDialog(root, result.output);
        });
    }

    void GitPanel::tagDialog(
        const std::filesystem::path &root,
        const std::string &tags) {
        const auto value = std::make_shared<ModalDialog>(
            _T("git_tags"),
            std::vector<std::string>{_T("git_create_tag"), _T("git_publish_tag"), _T("dialog_cancel")});
        value->add(*this);
        auto &box = value->getDialog();
        box.setDefaultButton(0);
        box.setCancelButton(2);
        box.getButton(1)->setEnabled(!tags.empty());
        auto &content = box.getContent();
        const auto label = content.create<Text>(Alignment::TOP, _T("git_tag_name"));
        const auto input = content.create<TextEdit>(Alignment::TOP);
        input->setSize(label->getRequestedWidth(), label->getRequestedHeight() + 2.0f * theme.COMPACT_PADDING);
        const auto error = content.create<Text>(Alignment::TOP);
        error->setTextColor(theme.ERROR_TEXT_COLOR);
        std::shared_ptr<TreeView> list;
        if (tags.empty()) {
            content.create<Text>(Alignment::FILL, _T("git_no_tags"));
        } else {
            list = content.create<TreeView>(Alignment::FILL);
            list->updateItems([&] {
                std::istringstream lines{tags};
                for (std::string name; std::getline(lines, name);) {
                    list->addItem(std::make_shared<Text>(name))->setUserData(name);
                }
            });
        }
        value->subscribe(
            UIEvent::OnSelectItem,
            box.id,
            [this, currentDialog = std::weak_ptr{value}, root, input, error, list](
                const EventMessage<UIEventItem> &event) {
                if (!dialog || dialog != currentDialog.lock()) {
                    return;
                }
                if (event.payload.index == 1) {
                    const auto selected = list ? list->getSelectedItem() : nullptr;
                    if (!selected) {
                        error->setText(_T("git_select_tag"));
                        return;
                    }
                    const auto name = std::any_cast<std::string>(selected->getUserData());
                    busy = true;
                    closeDialog();
                    pushTag(root, name);
                    return;
                }
                if (event.payload.index != 0) {
                    closeDialog();
                    finish(false);
                    return;
                }
                const auto name = input->getText();
                if (name.find_first_not_of(" \t\r\n") == std::string::npos) {
                    error->setText(_T("git_tag_name_required"));
                    return;
                }
                busy = true;
                closeDialog();
                git.setCommandLogging(true);
                git.createTag(root, name, [this, root, name](const GitHelper::Result &result) {
                    if (result.code != 0) {
                        report(result);
                        finish(false);
                        return;
                    }
                    pushTag(root, name);
                });
            });
        showDialog(value);
        input->setFocus();
    }

    void GitPanel::pushTag(
        const std::filesystem::path &root,
        const std::string &name) {
        git.setCommandLogging(true);
        git.pushTag(root, name, [this](GitHelper::Result result) {
            if (result.code != 0) {
                result.error = _T("git_publish_tag_failed") + std::string{"\n"} + result.error;
            }
            report(result, true);
            finish(false);
        });
    }

    void GitPanel::commitDialog(std::vector<GitHelper::Entry> entries) {
        const auto value = std::make_shared<ModalDialog>(
            _T("git_commit_message"),
            std::vector<std::string>{_T("git_commit"), _T("dialog_cancel")},
            480.0f,
            130.0f,
            "");
        value->add(*this);
        auto &box = value->getDialog();
        box.setDefaultButton(0);
        box.setCancelButton(1);
        auto &content = box.getContent();
        const auto input = content.create<TextEdit>("height=27", Alignment::TOP);
        const auto error = content.create<Text>(Alignment::TOP);
        error->setTextColor(Color{0.95f, 0.49f, 0.49f, 1.0f});
        value->subscribe(
            UIEvent::OnSelectItem,
            box.id,
            [this,
             currentDialog = std::weak_ptr{value},
             request = generation,
             input,
             error,
             entries = std::move(entries)](const EventMessage<UIEventItem> &event) {
                if (!dialog || dialog != currentDialog.lock()) {
                    return;
                }
                if (event.payload.index != 0) {
                    closeDialog();
                    if (pending) {
                        reload();
                    }
                    return;
                }
                if (request != generation) {
                    return;
                }
                const auto message = input->getText();
                if (message.find_first_not_of(" \t\r\n") == std::string::npos) {
                    error->setText(_T("git_message_required"));
                    return;
                }
                closeDialog();
                runAction(Action::COMMIT, entries, message);
            });
        showDialog(value);
        input->setFocus();
    }

    void GitPanel::restoreDialog(std::vector<GitHelper::Entry> entries) {
        const auto value = std::make_shared<ConfirmDialog>(
            _T("git_restore"),
            _T("git_restore_confirm"),
            std::vector<std::string>{_T("git_restore"), _T("dialog_cancel")},
            [weak = weak_from_this(), request = generation, entries = std::move(entries)](const int32 button) {
                const auto panel = std::static_pointer_cast<GitPanel>(weak.lock());
                if (!panel || !panel->dialog || request != panel->generation) {
                    return;
                }
                panel->closeDialog();
                if (button == ConfirmDialog::BUTTON_CONFIRM) {
                    panel->runAction(Action::RESTORE, entries);
                } else if (panel->pending) {
                    panel->reload();
                }
            },
            420.0f,
            100.0f,
            "");
        value->add(*this);
        showDialog(value);
    }

    void GitPanel::openDiff(const Row &row) {
        activeRepository = row.repository;
        const auto &repo = repositories[row.repository];
        const auto &entry = repo.status.entries[*row.entry];
        busy = true;
        updateButtons();
        const auto file = repo.status.root / std::filesystem::u8path(entry.path);
        git.setCommandLogging(false);
        git.diff(repo.status.root, entry, [this, path = entry.path, file](const GitHelper::Result &result) {
            busy = false;
            if (result.code == 0 && isVisible()) {
                ctx().events.pushFrom(getNativeWindow().id, OPEN_GIT_DIFF, GitDiff{file, path, result.output});
            } else {
                report(result);
            }
            finish(false);
        });
    }

    std::shared_ptr<Popup> GitPanel::fileMenu(
        const std::shared_ptr<TreeView::Item> &item,
        const float x,
        const float y) {
        if (busy || dialog || !item) {
            return nullptr;
        }
        const auto row = std::any_cast<Row>(&item->getUserData());
        if (!row || !row->entry) {
            return nullptr;
        }
        const auto &repo = repositories[row->repository];
        const auto &entry = repo.status.entries[*row->entry];
        std::error_code error;
        if (!std::filesystem::is_regular_file(repo.status.root / std::filesystem::u8path(entry.path), error)) {
            return nullptr;
        }
        return std::make_shared<GitFileMenu>(
            x,
            y,
            [weak = weak_from_this(), row = *row, request = generation](bool ignore) {
                const auto panel = std::static_pointer_cast<GitPanel>(weak.lock());
                if (!panel || panel->generation != request || panel->busy || panel->dialog) {
                    return;
                }
                panel->fileAction(row, ignore);
            });
    }

    void GitPanel::fileAction(
        const Row &row,
        const bool ignore) {
        tree->closeContextMenu();
        const auto &repo = repositories[row.repository];
        const auto &entry = repo.status.entries[*row.entry];
        if (ignore) {
            const auto error = GitHelper::ignore(repo.status.root, entry);
            report({.code = error.empty() ? 0 : -1, .error = error}, true);
            reload();
        } else {
            openFile(repo.status.root / std::filesystem::u8path(entry.path), 1);
        }
    }

}
