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

module etabli.edit.ui.menu.file_tree_view;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.event_handler_manager;
import etabli.event_manager;
import etabli.signal_manager;
import etabli.types;
import etabli.ui.popup;
import etabli.locale;
import etabli.ui.core;
import etabli.ui.alignment;
import etabli.ui.event;
import etabli.ui.menu;
import etabli.ui.text;

using namespace etabli::ui;

namespace etabli::edit {
    FileTreeViewMenu::FileTreeViewMenu(
        const float x,
        const float y,
        const unique_id windowId,
        std::filesystem::path path,
        std::filesystem::path directory,
        std::vector<std::filesystem::path> selection,
        const bool isFile,
        std::function<void()> closeMenu)
        : Popup{
              x,
              y},
          windowId{windowId},
          path{std::move(path)},
          directory{std::move(directory)},
          selection{std::move(selection)},
          isFile{isFile},
          closeMenu{std::move(closeMenu)} {}

    void FileTreeViewMenu::eventAttach() {
        Popup::eventAttach();
        setConsumeMouseEvent(true);
        const auto menu = create<MenuBox>(Alignment::FILL);
        menu->setResources();
        const auto newMenu = create<MenuBox>(Alignment::NONE);
        newMenu->setResources();
        const auto newDirectory = newMenu->addItem(_T("file_treeview_menu_directory"));
        const auto newFile = newMenu->addItem(_T("file_treeview_menu_file"));
        bool supportsRest{};
        ctx().signals.fire(QUERY_REST_SUPPORT, {windowId, supportsRest});
        const auto newRequest = supportsRest ? std::optional{newMenu->addItem(_T("rest_new_request"))} : std::nullopt;
        const auto create = menu->addSubmenu(_T("file_treeview_menu_new"), newMenu);
        const auto open = menu->addItem(_T("file_treeview_menu_open"));
        const auto find = menu->addItem(_T("file_treeview_menu_find"));
        const auto rename = menu->addItem(_T("file_treeview_menu_rename"));
        const auto remove = menu->addItem(_T("file_treeview_menu_remove"));
        const auto duplicate = menu->addItem(_T("file_treeview_menu_duplicate"));
        const auto history = menu->addItem(_T("file_treeview_menu_history"));
        const auto hasItem = selection.size() == 1 && !path.empty();
        const auto hasDirectory = !directory.empty();
        menu->getItem(create)->setEnabled(hasDirectory);
        menu->getItemShortcut(create)->setEnabled(hasDirectory);
        menu->getItem(open)->setEnabled(hasItem && isFile);
        menu->getItem(find)->setEnabled(hasDirectory);
        menu->getItem(rename)->setEnabled(hasItem);
        menu->getItem(remove)->setEnabled(!selection.empty());
        menu->getItem(duplicate)->setEnabled(hasItem && isFile);
        menu->getItem(history)->setEnabled(hasItem || (path.empty() && hasDirectory));
        hangFromAnchor(menu->getContentWidth() + getPadding() * 2, menu->getContentHeight() + getPadding() * 2);

        subscribe(
            UIEvent::OnSelectItem,
            newMenu->id,
            [this, newDirectory, newFile, newRequest](const EventMessage<UIEventItem> &event) {
                const auto index = event.payload.index;
                if (!directory.empty() && (index == newDirectory || index == newFile || index == newRequest)) {
                    const auto action = index == newDirectory ? FileAction::CREATE_DIRECTORY
                                        : index == newFile    ? FileAction::CREATE_FILE
                                                              : FileAction::CREATE_HTTP_REQUEST;
                    ctx().events.pushFrom(windowId, FILE_ACTION_REQUESTED, {action, directory, {}});
                    ctx().defer.push(closeMenu);
                }
            });
        subscribe(
            UIEvent::OnSelectItem,
            menu->id,
            [this, open, find, rename, remove, duplicate, history, hasItem, hasDirectory](
                const EventMessage<UIEventItem> &event) {
                const auto index = event.payload.index;
                if (index == open && hasItem && isFile) {
                    ctx().events.pushFrom(windowId, OPEN_SOURCE_FILE, path);
                } else if (index == find && hasDirectory) {
                    ctx().events.pushFrom(windowId, SEARCH_DIRECTORY, directory);
                } else if (index == rename && hasItem) {
                    ctx().events.pushFrom(windowId, FILE_ACTION_REQUESTED, {FileAction::RENAME, path, {}});
                } else if (index == remove && !selection.empty()) {
                    ctx().events.pushFrom(windowId, FILE_ACTION_REQUESTED, {FileAction::REMOVE, {}, selection});
                } else if (index == duplicate && hasItem && isFile) {
                    ctx().events.pushFrom(windowId, FILE_ACTION_REQUESTED, {FileAction::DUPLICATE, path, {}});
                } else if (index == history && (hasItem || (path.empty() && hasDirectory))) {
                    ctx().events.pushFrom(
                        windowId,
                        FILE_ACTION_REQUESTED,
                        {FileAction::HISTORY, path.empty() ? directory : path, {}});
                } else {
                    return;
                }
                ctx().defer.push(closeMenu);
            });
    }
}
