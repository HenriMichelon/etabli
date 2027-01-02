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

export module etabli.ui.file_chooser_dialog;

import std;
import etabli.types;
import etabli.geometry_2d;
import etabli.preferences_store;
import etabli.window_event;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.dialog;
import etabli.ui.directory_views;
import etabli.ui.icon_svg;
import etabli.ui.name_filter;
import etabli.ui.ruler_popup;
import etabli.ui.scroll_bar;
import etabli.ui.floating_window;
import etabli.ui.form_window;
import etabli.ui.text_edit;
import etabli.ui.tree_view;

namespace etabli::ui {
    export enum class FileChooserAction { OPEN_FILE, OPEN_DIRECTORY, SAVE_FILE };

    struct FileChooserViewState {
        bool listView{};
        float zoom{1.0f};
        bool showHiddenFiles{};
        float width{};
        float height{};

        bool operator==(const FileChooserViewState &) const = default;
    };

    struct FileChooserPresentation {
        FloatingWindowConfiguration window;
        FloatingWindowStyle frame;
        std::optional<FileChooserViewOptions> views;
        FileChooserViewState state;
        float actionRowHeight{};
    };

    export class FileChooserDialog : public FormWindow {
    public:
        FileChooserDialog(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const OpenFileDialog::SelectCallback &callback,
            const std::vector<OpenFileDialog::Filter> &filters,
            const std::string &defaultLocation,
            const std::string &title,
            FileChooserAction action,
            const std::string &suggestedName = "");

        void setMultipleSelection(const std::function<void(const std::vector<std::string> &)> &callback);

        void setFileFilter(const std::function<bool(const std::filesystem::path &)> &filter);
        void setNativeResizeScale(Point2D unitsPerPixel);
        void setToggleHiddenFilesShortcut(const std::function<bool(const Key &)> &matches);

        void _eventAttach() override;
        void onAttach() override;
        void onShow() override;
        void onResize() override;

        void onDetach() override;

        bool onShortcutKey(const Key &key) override;
        bool onKeyDown(KeyCode key) override;
        bool onTextInput(const std::string &text) override;
        void onUnhandledTextInput(const std::string &text) override;

        void cancel();

    private:
        OpenFileDialog::SelectCallback callback;
        std::vector<OpenFileDialog::Filter> filters;
        std::function<void(const std::vector<std::string> &)> multipleCallback;
        std::function<bool(const std::filesystem::path &)> fileFilter;
        std::function<bool()> openOnDoubleClick;
        std::filesystem::path directory;
        FileChooserAction action;
        std::string suggestedName;
        std::string selectLabel;
        std::string cancelLabel;
        float actionRowHeight;
        bool showHiddenFiles{false};
        std::shared_ptr<TextEdit> location;
        std::shared_ptr<TextEdit> filename;
        std::shared_ptr<TreeView> tree;

        std::optional<FileChooserViewOptions> viewOptions;
        std::optional<PreferencesStore> viewPreferences;
        FileChooserViewState viewState;
        FileChooserViewState savedViewState;
        DirectorySort directorySort;
        float horizontalScale{1.0f};
        std::optional<Point2D> nativeResizeScale;
        std::optional<Point2D> lastSize;
        std::vector<std::weak_ptr<Widget>> scaledWidgets;
        DirectoryViews views;
        NameFilter nameFilter;
        std::shared_ptr<VScrollBar> scroll;
        std::weak_ptr<RulerPopup> zoomPopup;
        std::vector<std::filesystem::path> history;
        std::size_t historyIndex{};
        std::vector<DirectoryEntry> directoryEntries;
        std::vector<DirectoryEntry> visibleEntries;

        FileChooserDialog(
            FileChooserPresentation presentation,
            const OpenFileDialogOptions &options,
            const OpenFileDialog::SelectCallback &callback,
            const std::vector<OpenFileDialog::Filter> &filters,
            const std::string &defaultLocation,
            FileChooserAction action,
            const std::string &suggestedName);

        Point2D currentSize() const;
        void scaleWidth(const std::shared_ptr<Widget> &widget);
        void createDirectoryViews();
        void connectDirectoryClicks(const Widget &view);
        void refreshDirectoryViews(bool preserveSelection);
        void setListView(bool listView);
        void toggleZoom(const Rect &anchor);
        void openPreferences(const Rect &anchor);
        void applyViewPreferences(const FloatingWindowViewPreferences &preferences);
        void toggleHiddenFiles();
        void stepHistory(int offset);
        void saveViewState();
        Widget &activeView() const;
        const DirectoryEntry *selectedEntry() const;

        bool accepts(const std::filesystem::path &path) const;

        static bool isHidden(const std::filesystem::path &path);

        bool showDirectory(
            const std::filesystem::path &path,
            bool recordHistory = true);

        void addEntry(
            const DirectoryEntry &entry,
            const std::string &label) const;

        void choose(int button);

        void chooseSavePath();

        void finishMultiple();

        void finish(const std::string &path);
    };
}
