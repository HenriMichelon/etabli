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

export module etabli.app.directory_window;

import std;
import etabli.app.thumbnail_cache;
import etabli.app.workbench_window;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.directory_watcher;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.ui.directory_views;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.types;
import etabli.ui.core;
import etabli.window_event;

export namespace etabli {
    struct FileClipboard {
        std::vector<std::filesystem::path> sources;
        bool move{};
    };

    class DirectoryWindow final : public WorkbenchWindow {
    public:
        DirectoryWindow(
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
            std::optional<WindowState> initialState);

        static WindowStateKey nativeGeometryKey(const WindowStateKey &key);
        void saveState();
        void setAvailableVolumeRoots(std::vector<std::filesystem::path> paths);
        const std::array<
            float,
            4> &
        getColumnWidths() const;
        std::optional<std::filesystem::path> getCurrentDirectory() const;

        void onAttach() override;
        void onDetach() override;
        bool handleInputShortcut(const Key &key);
        bool onShortcutKey(const Key &key) override;

    private:
        enum class Sort { NAME, TYPE, SIZE, DATE };
        enum class Activation { OPEN, ITEM_CLICK };
        enum class Action { OPEN, NEW_FOLDER, RENAME, COPY, CUT, PASTE, TRASH, DESKTOP_SHORTCUT };

        const ui::DirectoryColumnStyle columns;
        FileClipboard &clipboard;
        const WindowStateStore &windowStates;
        ThumbnailCache &thumbnails;
        const std::string rootTitle;
        WindowStateKey locationKey;
        const WindowStateKey columnStateKey;
        std::array<float, 4> columnWidths;
        bool columnWidthsChanged{};
        std::optional<std::filesystem::path> initialDirectory;
        std::optional<WindowState> initialState;
        std::vector<std::filesystem::path> roots;
        std::optional<std::vector<std::filesystem::path>> availableVolumeRoots;
        std::vector<std::filesystem::path> history;
        std::size_t historyIndex{};
        Rect lastSavedWindowRect;
        std::optional<Rect> lastNativeRect;
        std::optional<WindowState> savedState;
        Sort sort{Sort::NAME};
        bool descending{};
        std::unique_ptr<DirectoryWatcher> watcher;
        EventSubscriptions subscriptions;
        std::shared_ptr<ui::TextEdit> location;
        std::shared_ptr<ui::Text> status;
        std::optional<std::pair<std::filesystem::path, std::string>> refreshFailure;
        std::vector<ui::DirectoryEntry> directoryEntries;
        std::vector<ui::DirectoryEntry> entries;

        WindowStateKey currentStateKey() const;
        std::optional<Rect> getNativeRect() const;
        void showCurrentLocation();
        void navigate(const std::filesystem::path &path);
        void stepHistory(int direction);
        void goBack();
        void openDirectoryWindow(const std::filesystem::path &path);
        void activate(
            const std::filesystem::path &path,
            Activation activation = Activation::OPEN);
        bool isVolumeAvailable() const;
        void refresh();
        void paste();
        void transferSelection(
            FileClipboard contents,
            const std::filesystem::path &directory,
            bool fromClipboard);
        std::vector<std::filesystem::path> getFileDragPaths(
            float x,
            float y) const override;
        bool dropFiles(
            const std::vector<std::filesystem::path> &sources,
            float x,
            float y,
            bool copy,
            bool perform) override;
        void paste(
            const FileClipboard &contents,
            const std::filesystem::path &directory,
            const std::set<std::filesystem::path> &conflicts,
            bool replace,
            bool fromClipboard);
        void presentEntries(const std::set<std::filesystem::path> &selected);
        void showEntries(const std::set<std::filesystem::path> &selected);
        void clearView();
        void toggleView() override;
        void onZoomChanged() override;
        std::optional<std::uintmax_t> getItemSize(int32 index) const override;
        void onHiddenFilesChanged() override;
        void watchDirectory();
        void showError(
            const std::string &title,
            const std::string &message);
        void showRefreshError(const std::string &message);
        void showStatus(const std::string &message);
        std::shared_ptr<ui::Widget> createCell(
            int32 row,
            int32 column) const;
        void runAction(Action action);
        void startNameInput(std::optional<std::filesystem::path> source);
        void showMenu(
            float x,
            float y);
        std::set<std::filesystem::path> selectedPaths() const;
        bool isVolumeList() const;

        void onNameFilterChanged() override;
    };
}
