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

module etabli.edit.sources.editors_tab_bar;

import std;
import etabli.context;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.keymap;
import etabli.edit.local_history;
import etabli.edit.git_helper;
import etabli.timer;
import etabli.timers;
import etabli.edit.sources.diff_editor;
import etabli.edit.sources.local_history_editor;
import etabli.edit.sources.markdown_preview;
import etabli.edit.sources.source_editor;
import etabli.edit.sources.image_editor;
import etabli.edit.sources.source_editor_widget;
import etabli.edit.sources.source_tool_bar;
import etabli.edit.sources.text_position;
import etabli.edit.sources.text_search;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.signal_manager;
import etabli.ui.tooltip;
import etabli.event_manager;
import etabli.locale;
import etabli.native_window;
import etabli.resources.svg;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.confirm_dialog;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.tab_bar;
import etabli.ui.text;
import etabli.window_event;

namespace etabli::edit {
    namespace {
        std::filesystem::path markdownPreviewKey(const std::filesystem::path &path) {
            return std::filesystem::path{u8"markdown-preview/" + path.generic_u8string()};
        }
    }

    EditorsTabBar::EditorsTabBar(
        Context &context,
        const Theme &theme)
        : Widget{WIDGET},
          context{context},
          theme{theme} {}

    void EditorsTabBar::onAttach() {
        setPadding(0.0f);
        tabBar = create<ui::TabBar>(ui::Alignment::TOP);
        tabBar->setReorderable(true);
        tabBar->setSize(0.0f, theme.BAR_HEIGHT);
        subscribe(APPEARANCE_CHANGED, [this](const auto &event) { tabBar->setSize(0.0f, event.payload.BAR_HEIGHT); });
        const Widgets widgets{theme};
        nextLocation = widgets.addIconButton(*tabBar, "arrow-right", ui::Alignment::RIGHTCENTER);
        previousLocation = widgets.addIconButton(*tabBar, "arrow-left", ui::Alignment::RIGHTCENTER);
        nextLocation->setTabStop(false);
        previousLocation->setTabStop(false);
        updateNavigationButtons();
        context.tooltipManager.add(previousLocation, _T("source_navigation_back"));
        context.tooltipManager.add(nextLocation, _T("source_navigation_forward"));
        subscribe(ui::UIEvent::OnClick, previousLocation->id, [this](const auto &) { navigateHistory(true); });
        subscribe(ui::UIEvent::OnClick, nextLocation->id, [this](const auto &) { navigateHistory(false); });
        sourceToolBar.emplace(*this, context, theme);
        const auto treeBackground = getStyle().getOption("color_tree_background");
        content = create<ui::Panel>(treeBackground.empty() ? "" : "color=" + treeBackground, ui::Alignment::FILL);
        content->setDrawBackground(true);
        content->skipInvisibleChildren(true);
        skipInvisibleChildren(true);
        subscribe(ui::UIEvent::OnSelectItem, tabBar->id, [this](const auto &) {
            const auto index = tabBar->getSelected();
            if (index != ui::TabBar::NO_TAB) {
                focusEditor(std::any_cast<const std::filesystem::path &>(tabBar->getTabs()[index].userData));
            }
        });
        subscribe(SOURCE_DISK_CHECK_REQUESTED, [this](const auto &event) {
            if (event.windowId == context.window.id) {
                checkDiskChanges();
            }
        });
        pollDiskChanges();
        subscribe(CLOSE_SOURCE_TAB, id, [this](const auto &event) { requestClose(event.payload); });
        subscribe(OPEN_MARKDOWN_PREVIEW, [this](const auto &event) {
            if (event.windowId == context.window.id) {
                openMarkdownPreview(event.payload);
            }
        });
    }

    void EditorsTabBar::onDetach() {
        if (diskTimer) {
            diskTimer->stop();
        }
    }

    void EditorsTabBar::pollDiskChanges() {
        checkDiskChanges();
        diskTimer = ctx().timers.create(2.0f, [weak = weak_from_this()] {
            if (const auto widget = weak.lock()) {
                static_cast<EditorsTabBar &>(*widget).pollDiskChanges();
            }
        });
    }

    void EditorsTabBar::checkDiskChanges() {
        for (auto &[path, tab] : editors) {
            if (!tab.source) {
                continue;
            }
            const auto state = tab.source->readDiskState();
            if (tab.source->matchesDisk(state)) {
                tab.reportedDiskState.reset();
                continue;
            }
            if (state.bytes && !tab.source->getTextEditor()->isModified()) {
                if (tab.source->reloadFromDisk(state)) {
                    tab.reportedDiskState.reset();
                    refreshSourceTab(path);
                }
                continue;
            }
            if (activePath == path && !confirmingClose && !resolvingDiskChange && tab.reportedDiskState != state) {
                showDiskChange(path, state);
            }
        }
        updateNavigationButtons();
    }

    void EditorsTabBar::refreshSourceTab(const std::filesystem::path &path) {
        const auto &tab = editors.at(path);
        const auto &editor = tab.source->getTextEditor();
        const auto modified = editor->isModified();
        tab.modified->setVisible(modified);
        if (const auto preview = editors.find(markdownPreviewKey(path)); preview != editors.end()) {
            std::static_pointer_cast<MarkdownPreview>(preview->second.view)->setMarkdown(editor->getText());
        }
        if (activePath == path) {
            sourceToolBar->setSource(path.is_absolute() ? activePath : std::nullopt, editor->getLine(0));
            ctx().events.pushFrom(getNativeWindow().id, SAVE_AVAILABILITY_CHANGED, modified);
        }
    }

    void EditorsTabBar::showDiskChange(
        const std::filesystem::path &path,
        const SourceDiskState &state) {
        auto &tab = editors.at(path);
        tab.reportedDiskState = state;
        resolvingDiskChange = true;
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            tab.source->getTextEditor()->getFileName(),
            _T(state.bytes ? "source_disk_conflict" : "source_disk_unavailable"),
            state.bytes
                ? std::vector<std::string>{_T("source_disk_compare"), _T("source_disk_reload"), _T("source_disk_keep")}
                : std::vector<std::string>{_T("dialog_cancel")});
        dialog->setOnClose(
            [weak = weak_from_this(), confirmation = std::weak_ptr{dialog}, path, state](const int32 button) {
                if (const auto current = confirmation.lock()) {
                    current->close();
                }
                if (const auto widget = weak.lock()) {
                    auto &tabs = static_cast<EditorsTabBar &>(*widget);
                    tabs.resolvingDiskChange = false;
                    const auto source = tabs.findEditor(path);
                    if (!source || !state.bytes) {
                        return;
                    }
                    if (button == ui::ConfirmDialog::BUTTON_CONFIRM) {
                        tabs.openDiskDiff(path, state);
                    } else if (button == 1 && source->reloadFromDisk(state)) {
                        tabs.refreshSourceTab(path);
                    }
                }
            });
        dialog->add(*this);
        dialog->show();
    }

    void EditorsTabBar::openDiskDiff(
        const std::filesystem::path &path,
        const SourceDiskState &state) {
        const auto source = findEditor(path);
        const auto key = std::filesystem::path{u8"disk-diff/" + path.generic_u8string()};
        const auto found = editors.find(key);
        auto view = found == editors.end() ? std::make_shared<DiffEditor>(path, theme)
                                           : std::static_pointer_cast<DiffEditor>(found->second.view);
        if (found == editors.end()) {
            const auto &name = source->getTextEditor()->getFileName();
            addTab(key, view, {}, std::vformat(_T("source_disk_diff_title"), std::make_format_args(name)));
        }
        view->compareDisk(*state.bytes, source->getTextEditor()->getText());
        focusEditor(key);
    }

    bool EditorsTabBar::onShortcutKey(
        const Key &key,
        const ui::Widget &focusedWidget) {
        const auto command = Keymap::match(ShortcutContext::TAB_NAVIGATION, key);
        if (command == ShortcutCommand::NONE) {
            return false;
        }
        for (auto *widget = &focusedWidget; widget && widget != this; widget = widget->getParent()) {
            if (widget == content.get()) {
                const auto count = tabBar->getCount();
                const auto selected = tabBar->getSelected();
                if (count > 1 && selected != ui::TabBar::NO_TAB) {
                    const auto step = command == ShortcutCommand::PREVIOUS_TAB ? -1 : 1;
                    tabBar->select((selected + count + step) % count, true);
                }
                return true;
            }
        }
        return false;
    }

    std::shared_ptr<SourceEditor> EditorsTabBar::findEditor(const std::filesystem::path &path) const {
        const auto found = editors.find(path);
        return found == editors.end() ? nullptr : found->second.source;
    }

    bool EditorsTabBar::hasTab(const std::filesystem::path &path) const { return editors.contains(path); }

    void EditorsTabBar::addImage(
        const std::filesystem::path &path,
        const std::shared_ptr<ImageEditor> &image) {
        const auto name = path.filename().u8string();
        addTab(path, image, {}, std::string{name.begin(), name.end()});
    }

    void EditorsTabBar::openDiff(const GitDiff &diff) {
        const auto key = std::filesystem::path{u8"git-diff/" + diff.file.generic_u8string()};
        const auto existing = editors.find(key);
        if (existing == editors.end()) {
            const auto view = std::make_shared<DiffEditor>(diff.file, theme);
            addTab(key, view, {}, std::vformat(_T("git_diff_title"), std::make_format_args(diff.path)));
            view->setDiff(diff.text);
        } else {
            std::static_pointer_cast<DiffEditor>(existing->second.view)->setDiff(diff.text);
        }
        focusEditor(key);
    }

    void EditorsTabBar::openHistory(
        const std::filesystem::path &root,
        const std::filesystem::path &path,
        std::function<void(const std::filesystem::path &)> reopen) {
        const auto key = std::filesystem::path{u8"local-history/" + path.generic_u8string()};
        if (const auto existing = editors.find(key); existing != editors.end()) {
            std::static_pointer_cast<LocalHistoryEditor>(existing->second.view)->refresh();
        } else {
            const auto view = std::make_shared<LocalHistoryEditor>(
                root,
                path,
                [this, root, key, reopen = std::move(reopen)](const auto &target, const auto &snapshot) {
                    if (confirmingClose) {
                        return;
                    }
                    confirmClose(target, [this, root, key, target, snapshot, reopen] {
                        const auto failure = LocalHistory::restore(root, target, snapshot);
                        if (!failure.empty()) {
                            const auto dialog = std::make_shared<ui::ConfirmDialog>(
                                _T("file_treeview_menu_history"),
                                _T("local_history_restore_error") + failure,
                                std::vector<std::string>{_T("git_close")});
                            dialog->setOnClose([weak = std::weak_ptr{dialog}](const auto) {
                                if (const auto current = weak.lock()) {
                                    current->close();
                                }
                            });
                            dialog->add(*this);
                            dialog->show();
                            return;
                        }
                        if (hasTab(target)) {
                            closeEditor(target);
                            reopen(target);
                        }
                        if (const auto history = editors.find(key); history != editors.end()) {
                            std::static_pointer_cast<LocalHistoryEditor>(history->second.view)->refresh();
                            focusEditor(key);
                        }
                    });
                });
            const auto name = path.filename().u8string();
            addTab(key, view, {}, _T("file_treeview_menu_history") + " · " + std::string{name.begin(), name.end()});
        }
        focusEditor(key);
    }

    void EditorsTabBar::openMarkdownPreview(const std::filesystem::path &path) {
        const auto source = findEditor(path);
        if (!source) {
            return;
        }
        const auto key = markdownPreviewKey(path);
        if (!hasTab(key)) {
            const auto view = std::make_shared<MarkdownPreview>(path);
            addTab(key, view, {}, _T("source_preview_markdown") + " · " + source->getTextEditor()->getFileName());
            tabBar->moveTab(findTab(key), findTab(path) + 1);
            view->setMarkdown(source->getTextEditor()->getText());
        }
        focusEditor(key);
    }

    std::shared_ptr<ui::Text> EditorsTabBar::addTab(
        const std::filesystem::path &path,
        const std::shared_ptr<ui::Widget> &view,
        const std::shared_ptr<SourceEditor> &source,
        const std::string &name) {
        const auto label = std::make_shared<ui::Text>(name);
        const auto marker = std::make_shared<ui::Text>("•");
        marker->setVisible(false);
        marker->setConsumeMouseEvent(false);
        const auto closeButton = std::make_shared<ui::Button>();
        closeButton->setSize(20.0f, 20.0f);
        static const auto closeSvg = std::make_shared<SVG>(
            R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="M6 6l12 12M18 6L6 18" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>)svg",
            SVGBounds::DOCUMENT);
        const auto icon = closeButton->create<ui::IconSVG>(ui::Alignment::FILL, closeSvg);
        icon->setScale(0.8f);
        const auto index = tabBar->addTab(label, "", marker, closeButton);
        tabBar->setUserData(index, path);
        updateNavigationButtons();
        sourceToolBar->setVisible(true);
        content->setDrawBackground(false);

        const auto &row = tabBar->getTabs()[index].row;
        const auto requestClose = [target = id, path] { ctx().events.push(CLOSE_SOURCE_TAB, path, target); };
        row->subscribe(ui::UIEvent::OnMouseDown, row->id, [requestClose](const auto &event) {
            if (event.payload.button == MouseButton::middle) {
                requestClose();
            }
        });
        closeButton->subscribe(ui::UIEvent::OnClick, closeButton->id, [requestClose](const auto &) { requestClose(); });

        const auto fullPath = path.u8string();
        editors.emplace(
            path,
            EditorTab{
                view,
                source,
                marker,
                context.tooltipManager
                    .add(label, path.is_absolute() ? std::string{fullPath.begin(), fullPath.end()} : name, true)});
        view->setVisible(false);
        content->add(view, ui::Alignment::FILL);
        return marker;
    }

    void EditorsTabBar::addEditor(
        const std::filesystem::path &path,
        const std::shared_ptr<SourceEditor> &source) {
        const auto &editor = source->getTextEditor();
        const auto marker = addTab(path, source, source, editor->getFileName());
        marker->setVisible(editor->isModified());
        editor->setOnTextChange([this, path, weak = std::weak_ptr{source}] {
            if (const auto current = weak.lock()) {
                current->documentChanged();
                refreshSourceTab(path);
            }
        });
        editor->setOnUndoAvailabilityChange([this, path] {
            if (activePath == path) {
                publishUndoTarget();
            }
        });
        editor->setOnCaretMove([this, path] {
            if (activePath == path) {
                publishPosition();
            }
        });
        editor->setOnNavigation([this, path](const TextPosition from, const TextPosition to) {
            if (activePath == path) {
                recordNavigation(SourceNavigationPoint{path, from}, SourceNavigationPoint{path, to});
            }
        });
    }

    int32 EditorsTabBar::findTab(const std::filesystem::path &path) const {
        const auto &tabs = tabBar->getTabs();
        for (auto index = int32{0}; index < tabBar->getCount(); ++index) {
            if (std::any_cast<const std::filesystem::path &>(tabs[index].userData) == path) {
                return index;
            }
        }
        return ui::TabBar::NO_TAB;
    }

    void EditorsTabBar::focusEditor(const std::filesystem::path &path) {
        const auto found = editors.find(path);
        if (found == editors.end()) {
            return;
        }
        const auto &tab = found->second;
        std::erase(focusHistory, path);
        focusHistory.push_back(path);
        tabBar->select(findTab(path), false);
        if (activePath != path) {
            if (activePath) {
                editors.at(*activePath).view->setVisible(false);
            }
            activePath = path;
            sourceToolBar->setSource(
                path.is_absolute() && tab.source ? activePath : std::nullopt,
                tab.source ? std::string_view{tab.source->getTextEditor()->getLine(0)} : std::string_view{});
            tab.view->setVisible(true);
        }
        auto modified = false;
        if (tab.source) {
            const auto &editor = tab.source->getTextEditor();
            editor->setFocus();
            modified = editor->isModified();
        } else {
            tab.view->setFocus();
        }
        ctx().events.pushFrom(getNativeWindow().id, SAVE_AVAILABILITY_CHANGED, modified);
        publishPosition();
        publishUndoTarget();
    }

    std::optional<SourceNavigationPoint> EditorsTabBar::getNavigationPoint() const {
        if (const auto source = getActiveEditor()) {
            return SourceNavigationPoint{source->getPath(), source->getTextEditor()->getCaret()};
        }
        return lastNavigationPoint;
    }

    void EditorsTabBar::recordNavigation(
        const std::optional<SourceNavigationPoint> &from,
        const SourceNavigationPoint &to) {
        if (from == to) {
            return;
        }
        if (from && (backwardHistory.empty() || backwardHistory.back() != *from)) {
            backwardHistory.push_back(*from);
        }
        forwardHistory.clear();
        lastNavigationPoint = to;
        updateNavigationButtons();
    }

    void EditorsTabBar::clearNavigation() {
        backwardHistory.clear();
        forwardHistory.clear();
        lastNavigationPoint.reset();
        updateNavigationButtons();
    }

    void EditorsTabBar::navigateHistory(const bool backwards) {
        if (confirmingClose || resolvingDiskChange) {
            return;
        }
        auto &history = backwards ? backwardHistory : forwardHistory;
        auto &other = backwards ? forwardHistory : backwardHistory;
        const auto origin = getNavigationPoint();
        while (!history.empty()) {
            const auto point = std::move(history.back());
            history.pop_back();
            if (getActiveEditor() && origin == point) {
                continue;
            }
            bool restored = false;
            ctx().signals.fire(RESTORE_SOURCE_POSITION, {context.window.id, point, restored});
            if (restored) {
                if (origin && *origin != point && (other.empty() || other.back() != *origin)) {
                    other.push_back(*origin);
                }
                lastNavigationPoint = getNavigationPoint();
                break;
            }
        }
        updateNavigationButtons();
    }

    void EditorsTabBar::updateNavigationButtons() {
        const auto isAccessible = [this](const SourceNavigationPoint &point) {
            if (findEditor(point.path)) {
                return true;
            }
            std::error_code error;
            return std::filesystem::is_regular_file(point.path, error) && !error;
        };
        const auto hasDestination = [&](const std::vector<SourceNavigationPoint> &history) {
            return std::ranges::any_of(history | std::views::reverse, isAccessible);
        };
        const auto canGoBack = hasDestination(backwardHistory);
        const auto canGoForward = hasDestination(forwardHistory);
        previousLocation->setEnabled(canGoBack);
        nextLocation->setEnabled(canGoForward);
    }

    void EditorsTabBar::publishPosition() const {
        SourceStatus status;
        if (const auto source = getActiveEditor()) {
            const auto &editor = source->getTextEditor();
            status.position = TextPosition{editor->getCaret().line, editor->getCaretDisplayColumn()};
            status.fileType = editor->getLanguage();
        }
        ctx().events.pushFrom(getNativeWindow().id, SOURCE_CARET_MOVED, std::move(status));
    }

    void EditorsTabBar::publishUndoTarget() const {
        UndoTarget target{.windowId = getNativeWindow().id, .action = {}};
        if (const auto source = getActiveEditor(); source && !confirmingClose) {
            const auto &editor = source->getTextEditor();
            if (editor->canUndo()) {
                target.action = [weak = std::weak_ptr{editor}] {
                    if (const auto current = weak.lock()) {
                        current->undo();
                    }
                };
            }
        }
        ctx().signals.fire(UNDO_TARGET_CHANGED, std::move(target));
    }

    bool EditorsTabBar::save(
        const std::filesystem::path &path,
        std::function<void()> onSaved) {
        const auto source = findEditor(path);
        if (!source || resolvingDiskChange) {
            return false;
        }
        const auto state = source->readDiskState();
        if (source->matchesDisk(state)) {
            const auto saved = saveVersion(path, state);
            if (saved && onSaved) {
                onSaved();
            }
            return saved;
        }
        if (!state.bytes && !state.missing) {
            showDiskChange(path, state);
            return false;
        }
        resolvingDiskChange = true;
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            source->getTextEditor()->getFileName(),
            _T(state.missing ? "source_disk_confirm_recreate" : "source_disk_confirm_overwrite"),
            state.missing ? std::vector<std::string>{_T("source_disk_recreate"), _T("dialog_cancel")}
                          : std::vector<std::string>{
                                _T("source_disk_compare"),
                                _T("source_disk_overwrite"),
                                _T("dialog_cancel")});
        dialog->setOnClose(
            [weak = weak_from_this(), confirmation = std::weak_ptr{dialog}, path, state, onSaved = std::move(onSaved)](
                const int32 button) {
                if (const auto current = confirmation.lock()) {
                    current->close();
                }
                if (const auto widget = weak.lock()) {
                    auto &tabs = static_cast<EditorsTabBar &>(*widget);
                    tabs.resolvingDiskChange = false;
                    if (state.bytes && button == ui::ConfirmDialog::BUTTON_CONFIRM) {
                        if (tabs.findEditor(path)) {
                            tabs.openDiskDiff(path, state);
                        }
                    } else if (
                        button == (state.missing ? ui::ConfirmDialog::BUTTON_CONFIRM : 1) &&
                        tabs.saveVersion(path, state) && onSaved) {
                        onSaved();
                    }
                }
            });
        dialog->add(*this);
        dialog->show();
        return false;
    }

    bool EditorsTabBar::saveVersion(
        const std::filesystem::path &path,
        const SourceDiskState &state) {
        const auto source = findEditor(path);
        if (!source || !source->save(state)) {
            return false;
        }
        editors.at(path).reportedDiskState.reset();
        refreshSourceTab(path);
        return true;
    }

    bool EditorsTabBar::saveAllModified() {
        if (resolvingDiskChange) {
            return false;
        }
        for (const auto &[path, tab] : editors) {
            if (tab.source && tab.source->getTextEditor()->isModified() &&
                !tab.source->matchesDisk(tab.source->readDiskState())) {
                save(path);
                return false;
            }
        }
        for (const auto &[path, tab] : editors) {
            if (tab.source && tab.source->getTextEditor()->isModified() && !save(path)) {
                return false;
            }
        }
        return true;
    }

    void EditorsTabBar::saveActive() {
        if (activePath && !confirmingClose && !resolvingDiskChange) {
            save(*activePath);
        }
    }

    void EditorsTabBar::findActive(const bool replace) {
        if (const auto source = getActiveEditor(); source && !confirmingClose) {
            source->find(replace);
        }
    }

    void EditorsTabBar::closeActive() {
        if (activePath) {
            const auto path = *activePath;
            requestClose(path);
        }
    }

    std::vector<std::filesystem::path> EditorsTabBar::getOpenSources() const {
        std::vector<std::filesystem::path> paths;
        if (tabBar) {
            for (const auto &tab : tabBar->getTabs()) {
                const auto &path = std::any_cast<const std::filesystem::path &>(tab.userData);
                if (path.is_absolute()) {
                    paths.push_back(path);
                }
            }
        }
        return paths;
    }

    std::map<
        std::filesystem::path,
        TextSearchDocument>
    EditorsTabBar::snapshotSources() const {
        std::map<std::filesystem::path, TextSearchDocument> snapshots;
        for (const auto &[path, tab] : editors) {
            if (tab.source) {
                const auto &editor = tab.source->getTextEditor();
                snapshots.emplace(path, TextSearchDocument{path, editor->getText(), editor->getTextRevision()});
            }
        }
        return snapshots;
    }

    void EditorsTabBar::confirmCloseAll(std::function<void()> onConfirmed) {
        if (!confirmingClose && !resolvingDiskChange) {
            auto paths = getOpenSources();
            std::ranges::reverse(paths);
            confirmCloseAll(std::move(paths), std::move(onConfirmed));
        }
    }

    void EditorsTabBar::confirmCloseAll(
        std::vector<std::filesystem::path> paths,
        std::function<void()> onConfirmed) {
        while (!paths.empty()) {
            auto path = std::move(paths.back());
            paths.pop_back();
            const auto source = findEditor(path);
            if (source && source->getTextEditor()->isModified()) {
                confirmClose(path, [this, paths = std::move(paths), onConfirmed = std::move(onConfirmed)]() mutable {
                    confirmCloseAll(std::move(paths), std::move(onConfirmed));
                });
                return;
            }
        }
        onConfirmed();
    }

    void EditorsTabBar::closeAll() {
        while (!editors.empty()) {
            const auto path = std::any_cast<const std::filesystem::path &>(tabBar->getTabs().front().userData);
            closeEditor(path);
        }
    }

    void EditorsTabBar::requestClose(const std::filesystem::path &path) {
        if (hasTab(path) && !confirmingClose && !resolvingDiskChange) {
            confirmClose(path, [this, path] { closeEditor(path); });
        }
    }

    void EditorsTabBar::confirmClose(
        const std::filesystem::path &path,
        std::function<void()> onConfirmed) {
        const auto source = findEditor(path);
        if (!source || !source->getTextEditor()->isModified()) {
            onConfirmed();
            return;
        }
        const auto &editor = source->getTextEditor();
        confirmingClose = true;
        publishUndoTarget();
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            editor->getFileName(),
            _T("source_discard_changes"),
            std::vector<std::string>{_T("source_save"), _T("source_discard"), _T("dialog_cancel")});
        dialog->setOnClose(
            [weak = weak_from_this(), confirmation = std::weak_ptr{dialog}, path, onConfirmed = std::move(onConfirmed)](
                const int32 button) {
                const auto current = confirmation.lock();
                if (current) {
                    current->close();
                }
                if (const auto widget = weak.lock()) {
                    auto &tabs = static_cast<EditorsTabBar &>(*widget);
                    tabs.confirmingClose = false;
                    tabs.publishUndoTarget();
                    constexpr auto discardButton = 1;
                    if (button == discardButton) {
                        onConfirmed();
                    } else if (button == ui::ConfirmDialog::BUTTON_CONFIRM) {
                        tabs.save(path, onConfirmed);
                    }
                }
            });
        dialog->add(*this);
        dialog->show();
    }

    void EditorsTabBar::closeEditor(const std::filesystem::path &path) {
        const auto found = editors.find(path);
        if (found == editors.end()) {
            return;
        }
        const auto &source = found->second.source;
        if (source) {
            const auto preview = markdownPreviewKey(path);
            if (hasTab(preview)) {
                closeEditor(preview);
            }
        }
        const auto index = findTab(path);
        const auto wasActive = activePath == path;
        if (wasActive) {
            if (source && (!backwardHistory.empty() || !forwardHistory.empty())) {
                lastNavigationPoint = getNavigationPoint();
            }
            found->second.view->setVisible(false);
            activePath.reset();
            sourceToolBar->setSource(activePath);
            tabBar->select(ui::TabBar::NO_TAB, false);
        }
        if (source) {
            source->getTextEditor()->setOnTextChange({});
            source->getTextEditor()->setOnCaretMove({});
            source->getTextEditor()->setOnUndoAvailabilityChange({});
            source->getTextEditor()->setOnNavigation({});
            source->removeTooltips();
        }
        content->remove(found->second.view);
        context.tooltipManager.remove(found->second.tooltip);
        editors.erase(found);
        std::erase(focusHistory, path);
        tabBar->removeTab(index);
        updateNavigationButtons();
        if (editors.empty()) {
            sourceToolBar->setVisible(false);
            content->setDrawBackground(true);
            ctx().events.pushFrom(getNativeWindow().id, SAVE_AVAILABILITY_CHANGED, false);
            publishPosition();
            publishUndoTarget();
        } else if (wasActive) {
            if (!focusHistory.empty()) {
                const auto next = focusHistory.back();
                focusEditor(next);
            } else {
                const auto next = std::min(index, tabBar->getCount() - 1);
                focusEditor(std::any_cast<const std::filesystem::path &>(tabBar->getTabs()[next].userData));
            }
        }
    }
}
