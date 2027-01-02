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

export module etabli.app.workbench_window;

import std;
import etabli.app.desktop_shortcut;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.name_filter;
import etabli.ui.icon_grid;
import etabli.ui.icon_svg;
import etabli.ui.menu;
import etabli.ui.ruler_popup;
import etabli.ui.table;
import etabli.window_event;

export namespace etabli {
    class WorkbenchWindow : public ui::FloatingWindow {
    public:
        void setReferencePixelWidth(float width);
        float getZoom() const { return zoom; }
        bool isListView() const { return listView; }

        float getScrollPosition() const;
        void setScrollPosition(float position);

        bool showsHiddenFiles() const { return showHiddenFiles; }

        bool clearNameFilter() { return nameFilter.clear(); }

        void onAttach() override;
        void onDetach() override;

    protected:
        const theme::Theme &appearance;
        std::shared_ptr<ui::IconGrid> iconGrid;
        std::shared_ptr<ui::Table> table;

        WorkbenchWindow(
            ui::FloatingWindowConfiguration configuration,
            const theme::Theme &appearance,
            bool listView = false,
            float zoom = 1.0f,
            bool showHiddenFiles = false,
            bool wheelZoomEnabled = false);

        void createViews(bool multiSelection = false);
        void useItemClickPreference();
        bool activatesOnItemClick(bool doubleClick) const { return doubleClick || !openOnDoubleClick; }
        std::string formatFileSize(std::uintmax_t bytes) const;
        void onGotFocus() override;
        void setListView(bool enabled);
        void setZoom(float factor);
        void setShowHiddenFiles(bool enabled) { showHiddenFiles = enabled; }
        ui::Widget &activeView() const;
        int32 getSelectedIndex() const;
        int32 getItemAt(
            float x,
            float y) const;
        void connectDesktopShortcutMenu();
        virtual std::optional<DesktopShortcut> getDesktopShortcut(int32 row) const { return std::nullopt; }
        void onPointerClick(
            float x,
            float y) override;
        bool onShortcutKey(const Key &key) override;
        const std::set<int32> &getSelectedIndices() const;
        void setSelectedIndices(std::set<int32> indices);

        bool hasNameFilterFocus() const { return nameFilter.hasFocus(); }
        bool matchesNameFilter(std::string_view name) const { return nameFilter.matches(name); }
        virtual void onNameFilterChanged() = 0;

    private:
        ui::NameFilter nameFilter;

        Rect decorationActionAnchor;
        std::weak_ptr<ui::RulerPopup> zoomPopup;
        bool listView{};
        float zoom{1.0f};
        float referencePixelWidth{};
        bool showHiddenFiles{};
        bool wheelZoomEnabled{};
        bool openOnDoubleClick{};
        std::optional<std::tuple<int32, std::size_t, std::size_t, std::uintmax_t>> decorationSummary;

        std::any getDragPayload(
            float x,
            float y) const override;
        float getFileDragThreshold() const override;
        bool onTextInput(const std::string &text) override;
        void onUnhandledTextInput(const std::string &text) override;
        static float clampZoom(float factor);
        void applyZoom();
        bool onMouseWheel(
            float x,
            float y,
            bool upward) override;
        void changeZoom(float factor);
        void openPreferencesPopup();
        void toggleZoomPopup();
        void closeZoomPopup();
        void resetItemNavigation();
        void updateDecorationSummary();
        void setDecorationSummary(const std::string &summary);
        virtual std::optional<std::uintmax_t> getItemSize(int32) const { return std::nullopt; }
        virtual void toggleView() = 0;
        virtual void onZoomChanged() = 0;
        virtual void onHiddenFilesChanged();
    };
}
