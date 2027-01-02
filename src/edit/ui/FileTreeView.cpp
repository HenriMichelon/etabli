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

module etabli.edit.ui.file_tree_view;

import std;
import etabli.async_tasks_pool;
import etabli.context;
import etabli.deferred_actions;
import etabli.edit.events;
import etabli.edit.ignore_rules;
import etabli.edit.sources.editor_font;
import etabli.edit.ui.menu.file_tree_view;
import etabli.edit.ui.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.types;
import etabli.ui.arrow;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.popup;
import etabli.ui.selection;
import etabli.ui.text;
import etabli.ui.tree_view;
import etabli.utils;
import etabli.window_event;

namespace etabli::edit {
    namespace {
        std::string utf8(const std::u8string &value) { return {value.begin(), value.end()}; }

        std::vector<FileTreeEntry> listDirectory(
            const std::filesystem::path &root,
            const std::filesystem::path &directory,
            const IgnoreRules &ignores) {
            std::error_code error;
            std::vector<FileTreeEntry> entries;
            for (auto entry =
                     std::filesystem::directory_iterator{
                         directory,
                         std::filesystem::directory_options::skip_permission_denied,
                         error};
                 !error && entry != std::filesystem::directory_iterator{};
                 entry.increment(error)) {
                std::error_code statusError;
                const auto folder = std::filesystem::is_directory(entry->symlink_status(statusError));
                const auto relative = entry->path().lexically_relative(root);
                if (!ignores.isHiddenInTree(utf8(relative.generic_u8string()), folder)) {
                    entries.push_back({entry->path(), folder});
                }
            }
            std::ranges::sort(entries, [](const auto &left, const auto &right) {
                return left.directory != right.directory ? left.directory : left.path < right.path;
            });
            return entries;
        }
    }

    void FileTreeView::eventAttach() {
        TreeView::eventAttach();
        setSelectionMode(ui::SelectionMode::MULTI);
        subscribe(FILES_MOVED, [this](const auto &event) {
            if (event.windowId == getNativeWindow().id) {
                refreshDirectories(event.payload);
            }
        });
        subscribe(GIT_FILE_COLORS_CHANGED, [this](const auto &event) {
            if (event.windowId == getNativeWindow().id && event.payload.root == root) {
                gitColors = event.payload.colors;
                updateGitColors(getItems());
            }
        });
        setContextMenu([this](const auto &item, const float x, const float y) -> std::shared_ptr<ui::Popup> {
            const auto entry = item ? std::any_cast<FileTreeEntry>(&item->getUserData()) : nullptr;
            if (root.empty() || (item && !entry)) {
                return nullptr;
            }
            for (const auto &selected : contextSelection) {
                select(selected, true, false);
            }
            std::vector<std::filesystem::path> paths;
            for (const auto &selected : getSelectedItems()) {
                if (const auto value = std::any_cast<FileTreeEntry>(&selected->getUserData())) {
                    paths.push_back(value->path);
                }
            }
            const auto directory = !entry ? root : entry->directory ? entry->path : std::filesystem::path{};
            std::error_code error;
            const auto isFile = entry && !entry->directory && std::filesystem::is_regular_file(entry->path, error);
            return std::make_shared<FileTreeViewMenu>(
                x,
                y,
                getNativeWindow().id,
                entry ? entry->path : std::filesystem::path{},
                directory,
                std::move(paths),
                isFile,
                [weak = weak_from_this()] {
                    if (const auto tree = std::static_pointer_cast<FileTreeView>(weak.lock())) {
                        tree->closeContextMenu();
                    }
                });
        });
        setFont(loadEditorFont());
        subscribe(ui::UIEvent::OnDoubleClickItem, id, [this](const auto &event) {
            const auto item = std::dynamic_pointer_cast<Item>(event.payload.item);
            const auto entry = item ? std::any_cast<FileTreeEntry>(&item->getUserData()) : nullptr;
            if (!entry) {
                return;
            }
            if (entry->directory) {
                if (!item->children.empty()) {
                    expand(item, !item->expanded);
                }
            } else {
                ctx().events.pushFrom(getNativeWindow().id, OPEN_SOURCE_FILE, entry->path);
            }
        });
        subscribe(ui::UIEvent::OnExpandItem, id, [this](const auto &event) {
            const auto item = std::dynamic_pointer_cast<Item>(event.payload.item);
            const auto entry = item ? std::any_cast<FileTreeEntry>(&item->getUserData()) : nullptr;
            if (!entry || !entry->directory || item->expanded != event.payload.expanded ||
                findDirectory(entry->path) != item) {
                return;
            }
            if (!item->expanded) {
                expandingAll = false;
            } else if (!loaded.contains(entry->path) && !pending.contains(entry->path)) {
                requestListing(entry->path);
            }
        });
    }

    void FileTreeView::eventDetach() {
        cancelDrag();
        TreeView::eventDetach();
    }

    void FileTreeView::eventMouseLeave() {
        cancelDrag();
        TreeView::eventMouseLeave();
    }

    void FileTreeView::eventLostFocus() {
        cancelDrag();
        TreeView::eventLostFocus();
    }

    bool FileTreeView::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        const auto item = getItemAt(x, y);
        if (button == MouseButton::right) {
            cancelDrag();
            if (item && item->selected) {
                const auto selected = getSelectedItems();
                contextSelection.assign(selected.begin(), selected.end());
            }
        }
        const auto modifiers = getNativeWindow().getInputModifiers();
        const auto canDrag = button == MouseButton::left && isEnabled() && isVisible() && getBox() &&
                             getBox()->getRect().contains(x, y) && item &&
                             std::any_cast<FileTreeEntry>(&item->getUserData()) &&
                             !(item->handle && item->handle->isVisible() && item->handle->getRect().contains(x, y));
        std::list<std::shared_ptr<Item>> selected;
        if (button == MouseButton::left) {
            cancelDrag();
            if (canDrag && item->selected && !modifiers.ctrl && !modifiers.shift) {
                selected = getSelectedItems();
            }
        }
        const auto handled = TreeView::eventMouseDown(button, x, y);
        contextSelection.clear();
        if (canDrag && item->selected) {
            if (selected.empty()) {
                selected = getSelectedItems();
            }
            dragOrigin = {x, y};
            for (const auto &source : selected) {
                auto parent = source->getParentItem();
                while (parent && std::ranges::find(selected, parent) == selected.end()) {
                    parent = parent->getParentItem();
                }
                if (!parent) {
                    if (const auto entry = std::any_cast<FileTreeEntry>(&source->getUserData())) {
                        dragPaths.push_back(entry->path);
                    }
                }
            }
        }
        return handled;
    }

    bool FileTreeView::eventMouseMove(
        const uint32 buttonsState,
        const float x,
        const float y) {
        const auto handled = TreeView::eventMouseMove(buttonsState, x, y);
        if (dragPaths.empty()) {
            return handled;
        }
        if ((buttonsState & static_cast<uint32>(MouseButton::left)) == 0 || !isEnabled() || !isVisible()) {
            cancelDrag();
            return handled;
        }
        const auto dx = x - dragOrigin.x;
        const auto dy = y - dragOrigin.y;
        const auto threshold = Theme::TREEVIEW_DRAG_THRESHOLD;
        if (dragCursor == MouseCursor::arrow && dx * dx + dy * dy < threshold * threshold) {
            return handled;
        }
        const auto cursor = dropDirectory(x, y).empty() ? MouseCursor::dragForbidden : MouseCursor::dragMove;
        if (dragCursor != cursor) {
            dragCursor = cursor;
            getNativeWindow().setMouseCursor(cursor);
        }
        return true;
    }

    bool FileTreeView::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        const auto handled = TreeView::eventMouseUp(button, x, y);
        if (button != MouseButton::left) {
            return handled;
        }
        const auto dragging = dragCursor != MouseCursor::arrow;
        if (dragging) {
            if (auto directory = dropDirectory(x, y); !directory.empty()) {
                ctx().events.pushFrom(
                    getNativeWindow().id,
                    FILE_ACTION_REQUESTED,
                    {FileAction::MOVE, std::move(directory), std::move(dragPaths)});
            }
        }
        cancelDrag();
        return dragging || handled;
    }

    void FileTreeView::cancelDrag() {
        dragPaths.clear();
        if (dragCursor != MouseCursor::arrow) {
            dragCursor = MouseCursor::arrow;
            getNativeWindow().setMouseCursor(dragCursor);
        }
    }

    std::filesystem::path FileTreeView::dropDirectory(
        const float x,
        const float y) const {
        if (root.empty() || !isVisible() || !isEnabled() || !getBox() || !getBox()->getRect().contains(x, y)) {
            return {};
        }
        auto directory = root;
        if (const auto item = getItemAt(x, y)) {
            const auto entry = std::any_cast<FileTreeEntry>(&item->getUserData());
            if (!entry || !entry->directory) {
                return {};
            }
            directory = entry->path;
        }
        std::set<std::filesystem::path> destinations;
        for (const auto &source : dragPaths) {
            const auto relative = directory.lexically_relative(source);
            if (!relative.empty() && *relative.begin() != "..") {
                return {};
            }
            if (source.parent_path() == directory) {
                continue;
            }
            const auto destination = directory / source.filename();
            std::error_code error;
            const auto status = std::filesystem::symlink_status(destination, error);
            if (status.type() != std::filesystem::file_type::not_found || !destinations.insert(destination).second) {
                return {};
            }
        }
        return destinations.empty() ? std::filesystem::path{} : directory;
    }

    void FileTreeView::setRoot(
        const std::filesystem::path &directory,
        std::shared_ptr<const IgnoreRules> rules,
        std::set<std::filesystem::path> expandedDirectories) {
        cancelDrag();
        closeContextMenu();
        if (root != directory) {
            gitColors.clear();
        }
        root = directory;
        pendingExpansion = std::move(expandedDirectories);
        expandingAll = false;
        loaded.clear();
        pending.clear();
        removeAllItems();
        ignores = std::move(rules);
        if (!root.empty()) {
            requestListing(root);
        }
    }

    std::set<std::filesystem::path> FileTreeView::getExpandedDirectories() const {
        auto directories = pendingExpansion;
        const auto collect = [&](const auto &self, const auto &items) -> void {
            for (const auto &item : items) {
                const auto entry = std::any_cast<FileTreeEntry>(&item->getUserData());
                if (entry && entry->directory) {
                    if (isFiltered() ? item->expandedBeforeFilter : item->expanded) {
                        directories.insert(entry->path.lexically_relative(root));
                    }
                    self(self, item->children);
                }
            }
        };
        collect(collect, getItems());
        return directories;
    }

    void FileTreeView::setNameFilter(const std::string &text) {
        if (text.empty()) {
            removeFilter();
            return;
        }
        expandingAll = false;
        setFilter([query = to_lower(text)](const Item &item) {
            const auto entry = std::any_cast<FileTreeEntry>(&item.getUserData());
            return entry && to_lower(utf8(entry->path.filename().u8string())).contains(query);
        });
        loadFilterDirectories(getItems());
    }

    void FileTreeView::setIgnorePatterns(std::shared_ptr<const IgnoreRules> rules) {
        ignores = std::move(rules);
        updateGitColors(getItems());
        refreshLoadedDirectories();
    }

    void FileTreeView::refreshDirectories(const std::set<std::filesystem::path> &directories) {
        for (const auto &directory : directories) {
            if (loaded.contains(directory) || pending.contains(directory)) {
                requestListing(directory);
            }
        }
    }

    void FileTreeView::refreshLoadedDirectories() {
        auto directories = loaded;
        for (const auto &[directory, request] : pending) {
            directories.insert(directory);
        }
        refreshDirectories(directories);
    }

    void FileTreeView::requestListing(const std::filesystem::path &directory) {
        const auto request = ++nextRequest;
        pending.insert_or_assign(directory, request);
        ctx().asyncTasks.push(
            [weak = weak_from_this(), root = root, directory, request, ignores = ignores, &defer = ctx().defer] {
                if (weak.expired()) {
                    return;
                }
                auto entries = listDirectory(root, directory, *ignores);
                defer.push([weak, directory, request, entries = std::move(entries)] {
                    if (const auto widget = weak.lock(); widget && widget->isAttached()) {
                        static_cast<FileTreeView &>(*widget).acceptListing(directory, request, entries);
                    }
                });
            });
    }

    void FileTreeView::acceptListing(
        const std::filesystem::path &directory,
        const std::size_t request,
        const std::vector<FileTreeEntry> &entries) {
        const auto current = pending.find(directory);
        if (current == pending.end() || current->second != request) {
            return;
        }
        pending.erase(current);
        const auto parent = directory == root ? nullptr : findDirectory(directory);
        if (directory != root && !parent) {
            return;
        }
        loaded.insert(directory);
        const auto &items = parent ? parent->children : getItems();
        updateItems([&] {
            std::map<std::filesystem::path, bool> listing;
            for (const auto &entry : entries) {
                listing.emplace(entry.path, entry.directory);
            }
            for (auto it = items.begin(); it != items.end();) {
                const auto item = *it++;
                const auto entry = std::any_cast<FileTreeEntry>(&item->getUserData());
                if (entry && listing.contains(entry->path) && listing.at(entry->path) == entry->directory) {
                    continue;
                }
                if (entry && entry->directory) {
                    forgetDirectory(entry->path);
                }
                removeItem(item);
            }
            auto existing = items.begin();
            for (std::size_t position = 0; position < entries.size(); ++position) {
                const auto &entry = entries[position];
                if (existing != items.end() &&
                    std::any_cast<const FileTreeEntry &>((*existing)->getUserData()).path == entry.path) {
                    ++existing;
                    continue;
                }
                const auto label = std::make_shared<ui::Text>(utf8(entry.path.filename().u8string()));
                const auto item = parent ? addItem(parent, label, position) : addItem(label, position);
                item->setUserData(entry);
                label->setTextColor(entryColor(entry));
                if (entry.directory) {
                    addItem(item, std::make_shared<ui::Text>("…"));
                    if (pendingExpansion.erase(entry.path.lexically_relative(root))) {
                        if (isFiltered()) {
                            item->expandedBeforeFilter = true;
                        }
                        expand(item);
                        requestListing(entry.path);
                    }
                }
            }
            if (isFiltered()) {
                loadFilterDirectories(items);
            } else if (expandingAll && (!parent || parent->expanded)) {
                expandDirectories(items);
            }
        });
        if (pending.empty()) {
            expandingAll = false;
        }
    }

    void FileTreeView::updateGitColors(const std::list<std::shared_ptr<Item>> &items) const {
        for (const auto &item : items) {
            if (const auto entry = std::any_cast<FileTreeEntry>(&item->getUserData())) {
                std::static_pointer_cast<ui::Text>(item->item)->setTextColor(entryColor(*entry));
                if (entry->directory) {
                    updateGitColors(item->children);
                }
            }
        }
    }

    Color FileTreeView::entryColor(const FileTreeEntry &entry) const {
        const auto relative = entry.path.lexically_relative(root);
        if (const auto color = gitColors.find(relative); color != gitColors.end()) {
            return color->second;
        }
        if (ignores->matchesGitIgnore(utf8(relative.generic_u8string()), entry.directory)) {
            return Theme::TREEVIEW_GIT_IGNORED_COLOR;
        }
        return Color{0, 0, 0, 0};
    }

    void FileTreeView::setAllExpanded(const bool expanded) {
        if (isFiltered()) {
            expandAll(expanded);
            return;
        }
        expandingAll = expanded;
        if (!expanded) {
            pendingExpansion.clear();
            expandAll(false);
            return;
        }
        updateItems([this] { expandDirectories(getItems()); });
        if (pending.empty()) {
            expandingAll = false;
        }
    }

    void FileTreeView::loadFilterDirectories(const std::list<std::shared_ptr<Item>> &items) {
        for (const auto &item : items) {
            const auto entry = std::any_cast<FileTreeEntry>(&item->getUserData());
            if (!entry || !entry->directory) {
                continue;
            }
            if (loaded.contains(entry->path)) {
                loadFilterDirectories(item->children);
            } else if (!pending.contains(entry->path)) {
                requestListing(entry->path);
            }
        }
    }

    void FileTreeView::expandDirectories(const std::list<std::shared_ptr<Item>> &items) {
        for (const auto &item : items) {
            const auto entry = std::any_cast<FileTreeEntry>(&item->getUserData());
            if (!entry || !entry->directory || item->children.empty()) {
                continue;
            }
            expand(item);
            if (loaded.contains(entry->path)) {
                expandDirectories(item->children);
            } else if (!pending.contains(entry->path)) {
                requestListing(entry->path);
            }
        }
    }

    void FileTreeView::forgetDirectory(const std::filesystem::path &directory) {
        const auto inDirectory = [&directory](const auto &path) {
            const auto relative = path.lexically_relative(directory);
            return !relative.empty() && *relative.begin() != "..";
        };
        std::erase_if(pendingExpansion, [&](const auto &path) { return inDirectory(root / path); });
        std::erase_if(loaded, [&](const auto &path) { return inDirectory(path); });
        std::erase_if(pending, [&](const auto &entry) { return inDirectory(entry.first); });
    }

    std::shared_ptr<FileTreeView::Item> FileTreeView::findDirectory(const std::filesystem::path &directory) const {
        const auto relative = directory.lexically_relative(root);
        const auto *items = &getItems();
        auto path = root;
        std::shared_ptr<Item> found;
        for (const auto &part : relative) {
            path /= part;
            const auto it = std::ranges::find_if(*items, [&path](const auto &item) {
                const auto entry = std::any_cast<FileTreeEntry>(&item->getUserData());
                return entry && entry->directory && entry->path == path;
            });
            if (it == items->end()) {
                return nullptr;
            }
            found = *it;
            items = &found->children;
        }
        return found;
    }
}
