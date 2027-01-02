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

export module etabli.app.trash_window;

import std;
import etabli.app.file_operations;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.app.workbench_window;
import etabli.geometry_2d;

export namespace etabli {
    class TrashWindow final : public WorkbenchWindow {
    public:
        TrashWindow(
            Rect workspace,
            Rect initialRect,
            const theme::Theme &appearance,
            const WindowStateStore &windowStates,
            const std::optional<WindowState> &saved);

        void onAttach() override;
        void refresh();
        WindowState getState() const;
        void saveState() const;

    private:
        static constexpr int DELETION_DATE_COLUMN{1};

        const WindowStateStore &windowStates;
        std::vector<TrashEntry> trashEntries;
        std::vector<TrashEntry> entries;
        int sortColumn{};
        bool sortDescending{};

        std::set<std::string> selectedIds() const;
        void sortEntries();
        void showEntries(const std::set<std::string> &selected);
        void showMenu(
            float x,
            float y);
        void confirmDeletion(const std::vector<TrashEntry> &selection);
        void applyAction(
            const std::vector<TrashEntry> &selection,
            TrashAction action);
        void toggleView() override;
        void onZoomChanged() override;
        void onHiddenFilesChanged() override;

        void onNameFilterChanged() override;
    };
}
