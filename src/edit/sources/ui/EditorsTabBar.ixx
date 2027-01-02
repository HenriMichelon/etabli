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

export module etabli.edit.sources.editors_tab_bar;

import std;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.sources.source_tool_bar;
import etabli.edit.sources.text_search;
import etabli.edit.ui.theme;
import etabli.edit.sources.source_editor;
import etabli.edit.sources.image_editor;
import etabli.timer;
import etabli.types;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.tab_bar;
import etabli.ui.text;
import etabli.ui.tooltip;
import etabli.window_event;

export namespace etabli::edit {
    struct EditorTab {
        std::shared_ptr<ui::Widget> view;
        std::shared_ptr<SourceEditor> source;
        std::shared_ptr<ui::Text> modified;
        std::shared_ptr<ui::Tooltip> tooltip;
        std::optional<SourceDiskState> reportedDiskState;
    };

    class EditorsTabBar : public ui::Widget {
    public:
        EditorsTabBar(
            Context &context,
            const Theme &theme);

        void onAttach() override;
        void onDetach() override;
        bool onShortcutKey(
            const Key &key,
            const ui::Widget &focusedWidget) override;
        std::shared_ptr<SourceEditor> findEditor(const std::filesystem::path &path) const;
        bool hasTab(const std::filesystem::path &path) const;
        void addImage(
            const std::filesystem::path &path,
            const std::shared_ptr<ImageEditor> &image);
        void addEditor(
            const std::filesystem::path &path,
            const std::shared_ptr<SourceEditor> &source);
        void openDiff(const GitDiff &diff);
        void openHistory(
            const std::filesystem::path &root,
            const std::filesystem::path &path,
            std::function<void(const std::filesystem::path &)> reopen);
        void focusEditor(const std::filesystem::path &path);
        std::optional<SourceNavigationPoint> getNavigationPoint() const;
        void recordNavigation(
            const std::optional<SourceNavigationPoint> &from,
            const SourceNavigationPoint &to);
        void clearNavigation();
        std::shared_ptr<SourceEditor> getActiveEditor() const { return activePath ? findEditor(*activePath) : nullptr; }
        void saveActive();
        bool saveAllModified();
        void findActive(bool replace);
        void closeActive();
        std::vector<std::filesystem::path> getOpenSources() const;
        std::map<
            std::filesystem::path,
            TextSearchDocument>
        snapshotSources() const;
        void confirmCloseAll(std::function<void()> onConfirmed);
        void closeAll();

    private:
        Context &context;
        const Theme &theme;
        std::optional<SourceToolBar> sourceToolBar;
        std::shared_ptr<ui::TabBar> tabBar;
        std::shared_ptr<ui::Widget> content;
        std::map<std::filesystem::path, EditorTab> editors;
        std::vector<std::filesystem::path> focusHistory;
        std::optional<std::filesystem::path> activePath;
        std::vector<SourceNavigationPoint> backwardHistory;
        std::vector<SourceNavigationPoint> forwardHistory;
        std::optional<SourceNavigationPoint> lastNavigationPoint;
        std::shared_ptr<ui::Button> previousLocation;
        std::shared_ptr<ui::Button> nextLocation;
        bool confirmingClose{false};
        bool resolvingDiskChange{false};
        std::shared_ptr<Timer> diskTimer;

        std::shared_ptr<ui::Text> addTab(
            const std::filesystem::path &path,
            const std::shared_ptr<ui::Widget> &view,
            const std::shared_ptr<SourceEditor> &source,
            const std::string &name);
        int32 findTab(const std::filesystem::path &path) const;
        void openMarkdownPreview(const std::filesystem::path &path);
        void navigateHistory(bool backwards);
        void updateNavigationButtons();
        void publishPosition() const;
        void publishUndoTarget() const;
        void pollDiskChanges();
        void checkDiskChanges();
        void refreshSourceTab(const std::filesystem::path &path);
        void showDiskChange(
            const std::filesystem::path &path,
            const SourceDiskState &state);
        void openDiskDiff(
            const std::filesystem::path &path,
            const SourceDiskState &state);
        bool save(
            const std::filesystem::path &path,
            std::function<void()> onSaved = {});
        bool saveVersion(
            const std::filesystem::path &path,
            const SourceDiskState &state);
        void requestClose(const std::filesystem::path &path);
        void confirmClose(
            const std::filesystem::path &path,
            std::function<void()> onConfirmed);
        void confirmCloseAll(
            std::vector<std::filesystem::path> paths,
            std::function<void()> onConfirmed);
        void closeEditor(const std::filesystem::path &path);
    };
}
