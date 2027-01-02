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

module etabli.app.workbench_window;

import std;
import etabli.app.desktop_shortcut;
import etabli.ui.directory_views;
import etabli.app.theme;
import etabli.context;
import etabli.app.events;
import etabli.app.preferences;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.main_loop;
import etabli.native_window;
import etabli.resources.font;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.grid;
import etabli.ui.icon;
import etabli.ui.icon_grid;
import etabli.ui.icon_svg;
import etabli.ui.menu;
import etabli.ui.panel;
import etabli.ui.ruler_popup;
import etabli.ui.scroll_bar;
import etabli.ui.table;
import etabli.ui.value_select;
import etabli.utils;
import etabli.window_backend;
import etabli.window_event;

namespace etabli {
    int32 WorkbenchWindow::getItemAt(
        float x,
        float y) const {
        if (!iconGrid || !table) {
            return ui::IconGrid::NO_ITEM;
        }
        return isListView() ? table->getRowAt(x, y) : iconGrid->getItemAt(x, y);
    }

    std::any WorkbenchWindow::getDragPayload(
        float x,
        float y) const {
        if (const auto shortcut = getDesktopShortcut(getItemAt(x, y))) {
            return *shortcut;
        }
        return {};
    }

    float WorkbenchWindow::getFileDragThreshold() const { return theme::DIRECTORY_DRAG_THRESHOLD; }

    void WorkbenchWindow::connectDesktopShortcutMenu() {
        const auto openMenu = [this](const auto &event) {
            if (event.payload.button != MouseButton::right) {
                return;
            }
            const auto shortcut = getDesktopShortcut(getSelectedIndex());
            if (!shortcut) {
                return;
            }
            const auto origin = getRect();
            getNativeWindow().addUiWindow(
                std::make_shared<ui::PopupMenu>(
                    Rect{origin.x + event.payload.x, origin.y + event.payload.y, 0, 0},
                    [](ui::MenuBox &menu) { menu.addItem(_T("etabli_show_on_desktop")); },
                    [shortcut = *shortcut](int index) {
                        if (index == 0) {
                            ctx().events.push(CREATE_DESKTOP_SHORTCUTS, {{shortcut}});
                        }
                    }));
        };
        subscribe(ui::UIEvent::OnMouseDown, iconGrid->id, openMenu);
        subscribe(ui::UIEvent::OnMouseDown, table->id, openMenu);
    }

    WorkbenchWindow::WorkbenchWindow(
        ui::FloatingWindowConfiguration configuration,
        const theme::Theme &appearance,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        bool wheelZoomEnabled)
        : FloatingWindow{
              std::move(configuration),
              appearance.createWorkbenchWindowStyle()},
          appearance{appearance},
          listView{listView},
          zoom{clampZoom(zoom)},
          showHiddenFiles{showHiddenFiles},
          wheelZoomEnabled{wheelZoomEnabled} {}

    float WorkbenchWindow::clampZoom(float factor) {
        return std::clamp(
            factor,
            theme::Theme::MIN_ICON_ZOOM_PERCENT / 100.0f,
            theme::Theme::MAX_ICON_ZOOM_PERCENT / 100.0f);
    }

    void WorkbenchWindow::onAttach() {
        FloatingWindow::onAttach();
        subscribe(MainLoop::PROCESS, [this](const auto &) { updateDecorationSummary(); });
        setTitleActions(
            {
                .iconTheme = appearance.getIconTheme(),
                .buttonResource = appearance.getTitleActionButtonResource(),
                .iconResource = appearance.getTitleActionIconResource(),
                .preferencesLabel = _T("etabli_window_preferences"),
                .zoomLabel = _T("etabli_zoom"),
                .showIconsLabel = _T("etabli_show_icons"),
                .showListLabel = _T("etabli_show_list"),
                .fallbackHeight = appearance.getSettingsFieldHeight(),
                .iconScale = appearance.getIconScale(),
                .iconStrokeWidth = appearance.getIconStrokeWidth(),
            },
            listView,
            [this](WindowDecorationAction action, const Rect &anchor) {
                resetItemNavigation();
                decorationActionAnchor = anchor;
                switch (action) {
                case WindowDecorationAction::preferences:
                    openPreferencesPopup();
                    break;
                case WindowDecorationAction::zoom:
                    toggleZoomPopup();
                    break;
                case WindowDecorationAction::toggleView:
                    toggleView();
                    break;
                }
            });
        nameFilter.attach(*this, getContent(), appearance.getSettingsFieldHeight(), [this] {
            onNameFilterChanged();
            setScrollPosition(0.0f);
        });
    }

    std::string WorkbenchWindow::formatFileSize(std::uintmax_t bytes) const {
        return ui::DirectoryViews::formatFileSize(bytes, appearance.createDirectoryColumnStyle());
    }

    void WorkbenchWindow::updateDecorationSummary() {
        if (!iconGrid || !table) {
            return;
        }
        const auto count = listView ? table->getModelRowCount() : iconGrid->getItemCount();
        const auto &selected = getSelectedIndices();
        const auto selectedCount = selected.size();
        std::uintmax_t bytes = 0;
        std::size_t knownCount = 0;
        for (const auto index : selected) {
            if (const auto size = getItemSize(index);
                size && *size <= std::numeric_limits<std::uintmax_t>::max() - bytes) {
                bytes += *size;
                ++knownCount;
            }
        }
        const auto summary = std::tuple{count, selectedCount, knownCount, bytes};
        if (decorationSummary == summary) {
            return;
        }
        decorationSummary = summary;
        if (selected.empty()) {
            setDecorationSummary(
                std::vformat(
                    _T(count == 1 ? "etabli_summary_item" : "etabli_summary_items"),
                    std::make_format_args(count)));
            return;
        }
        const auto selection = std::vformat(
            _T(selectedCount == 1 ? "etabli_summary_selected_item" : "etabli_summary_selected_items"),
            std::make_format_args(selectedCount));
        const auto size = knownCount ? formatFileSize(bytes) : std::string{};
        const auto key = knownCount == selectedCount ? "etabli_summary_selection_size"
                         : knownCount                ? "etabli_summary_selection_known_size"
                                                     : "etabli_summary_selection_unknown_size";
        setDecorationSummary(std::vformat(_T(key), std::make_format_args(selection, size)));
    }

    void WorkbenchWindow::setDecorationSummary(const std::string &summary) {
        if (usesNativeFrame()) {
            getNativeWindow().updateDecorationSummary(summary);
        } else {
            setFrameSummary(summary);
        }
    }

    void WorkbenchWindow::setReferencePixelWidth(float width) {
        referencePixelWidth = width;
        if (iconGrid) {
            iconGrid->setReferencePixelWidth(width);
        }
    }

    void WorkbenchWindow::useItemClickPreference() {
        const auto updateClickMode = [this](bool doubleClick) {
            openOnDoubleClick = doubleClick;
            iconGrid->setClearSelectionOnClick(!doubleClick);
            table->setClearSelectionOnClick(!doubleClick);
        };
        updateClickMode(EtabliPreferences{}.getOpenOnDoubleClick());
        subscribe(OPEN_ON_DOUBLE_CLICK_CHANGED, [updateClickMode](const auto &event) {
            updateClickMode(event.payload);
        });
    }

    void WorkbenchWindow::createViews(bool multiSelection) {
        ui::DirectoryViews views;
        const auto style = appearance.createDirectoryViewsStyle();
        views.create(getContent(), style, getScrollBar(), multiSelection, listView);
        views.icons->setReferencePixelWidth(referencePixelWidth);
        views.setZoom(style, zoom);
        iconGrid = std::move(views.icons);
        table = std::move(views.list);
    }

    void WorkbenchWindow::onGotFocus() {
        FloatingWindow::onGotFocus();
        if (iconGrid && table && !getFocusedWidget()) {
            activeView().setFocus();
        }
    }

    void WorkbenchWindow::onDetach() {
        decorationSummary.reset();
        nameFilter.detach();
        closeZoomPopup();
        table.reset();
        iconGrid.reset();
        FloatingWindow::onDetach();
    }

    float WorkbenchWindow::getScrollPosition() const { return getScrollBar()->getValue(); }

    void WorkbenchWindow::setScrollPosition(float position) { getScrollBar()->setValue(position); }

    void WorkbenchWindow::setListView(bool enabled) {
        if (listView == enabled) {
            return;
        }
        const auto hadFocus = getFocusedWidget().get() == &activeView();
        activeView().setVisible(false);
        listView = enabled;
        closeZoomPopup();
        updateTitleActionView(listView);
        getScrollBar()->setValue(0);
        activeView().setVisible(true);
        if (hadFocus) {
            activeView().setFocus();
        }
    }

    void WorkbenchWindow::setZoom(float factor) {
        zoom = clampZoom(factor);
        applyZoom();
    }

    ui::Widget &WorkbenchWindow::activeView() const {
        if (listView) {
            return *table;
        }
        return *iconGrid;
    }

    int32 WorkbenchWindow::getSelectedIndex() const {
        return listView ? table->getSelectedRow() : iconGrid->getSelectedIndex();
    }

    void WorkbenchWindow::onPointerClick(
        float x,
        float y) {
        if (!iconGrid || !table) {
            return;
        }
        const auto hitItem = listView ? table->getRowAt(x, y) != ui::Table::NO_ROW
                                      : iconGrid->getItemAt(x, y) != ui::IconGrid::NO_ITEM;
        if (!hitItem) {
            resetItemNavigation();
        }
    }

    void WorkbenchWindow::resetItemNavigation() {
        if (!iconGrid || !table) {
            return;
        }
        iconGrid->setSelectedIndex(ui::IconGrid::NO_ITEM);
        table->clearSelection();
        auto &view = activeView();
        if (getFocusedWidget().get() == &view && !view.isMouseMoveOnFocus()) {
            clearFocusedWidget();
        }
    }

    bool WorkbenchWindow::onShortcutKey(const Key &key) {
        if (!iconGrid || !table || key.modifiers.ctrl || key.modifiers.alt || key.modifiers.super) {
            return false;
        }
        if (hasNameFilterFocus()) {
            return ui::DirectoryViews::navigateSelection(key, listView, *iconGrid, *table);
        }
        auto &view = activeView();
        const auto &focused = getFocusedWidget();
        if (focused && focused.get() != &view) {
            return false;
        }
        const auto count = listView ? table->getModelRowCount() : iconGrid->getItemCount();
        if (count == 0) {
            return false;
        }
        if (key.code != KeyCode::tab) {
            const auto vertical = key.code == KeyCode::up || key.code == KeyCode::down;
            const auto horizontal = key.code == KeyCode::left || key.code == KeyCode::right;
            if (!focused && (vertical || (!listView && horizontal))) {
                view.setFocus();
                return view.eventKeyDown(key.code);
            }
            return false;
        }
        return ui::DirectoryViews::navigateSelection(key, listView, *iconGrid, *table);
    }

    const std::set<int32> &WorkbenchWindow::getSelectedIndices() const {
        return listView ? table->getSelectedIndices() : iconGrid->getSelectedIndices();
    }

    void WorkbenchWindow::setSelectedIndices(std::set<int32> indices) {
        if (listView) {
            table->setSelectedIndices(std::move(indices));
        } else {
            iconGrid->setSelectedIndices(std::move(indices));
        }
    }

    void WorkbenchWindow::applyZoom() {
        ui::DirectoryViews{iconGrid, table}.setZoom(appearance.createDirectoryViewsStyle(), zoom);
    }

    void WorkbenchWindow::openPreferencesPopup() {
        closeZoomPopup();
        openViewPreferences(
            decorationActionAnchor,
            {listView, zoom, showsHiddenFiles()},
            [this](const ui::FloatingWindowViewPreferences &preferences) {
                const auto hiddenChanged = showsHiddenFiles() != preferences.showHiddenFiles;
                const auto zoomChanged = zoom != preferences.zoom;
                setShowHiddenFiles(preferences.showHiddenFiles);
                if (zoomChanged) {
                    setZoom(preferences.zoom);
                }
                if (isListView() != preferences.listView) {
                    toggleView();
                } else if (zoomChanged && !hiddenChanged) {
                    onZoomChanged();
                }
                if (hiddenChanged) {
                    onHiddenFilesChanged();
                }
            });
    }

    void WorkbenchWindow::onHiddenFilesChanged() { onZoomChanged(); }

    bool WorkbenchWindow::onMouseWheel(
        float x,
        float y,
        bool upward) {
        if (!wheelZoomEnabled || !iconGrid || !table || !activeView().getRect().contains(x, y)) {
            return false;
        }
        const auto modifiers = getNativeWindow().getInputModifiers();
        if (!modifiers.ctrl || modifiers.alt || modifiers.shift || modifiers.super) {
            return false;
        }
        const auto step = theme::Theme::ICON_ZOOM_STEP_PERCENT / 100.0f;
        changeZoom(zoom + (upward ? step : -step));
        return true;
    }

    void WorkbenchWindow::changeZoom(float factor) {
        factor = clampZoom(factor);
        if (zoom != factor) {
            setZoom(factor);
            onZoomChanged();
        }
    }

    void WorkbenchWindow::toggleZoomPopup() {
        if (!zoomPopup.expired()) {
            closeZoomPopup();
            return;
        }

        const auto &button = decorationActionAnchor;
        const auto &origin = getRect();
        const auto popup = std::make_shared<ui::RulerPopup>(
            Rect{origin.x + button.x, origin.y + button.y, button.width, button.height},
            appearance.getZoomRulerPopupStyle(),
            _T("etabli_zoom"),
            theme::Theme::MIN_ICON_ZOOM_PERCENT,
            theme::Theme::MAX_ICON_ZOOM_PERCENT,
            zoom * 100.0f,
            theme::Theme::ICON_ZOOM_STEP_PERCENT,
            [self = weak_from_this()](float value) {
                if (const auto owner = self.lock(); owner && owner->isAttached()) {
                    auto &window = static_cast<WorkbenchWindow &>(*owner);
                    window.changeZoom(value / 100.0f);
                }
            });
        popup->inheritStyle(*this);
        zoomPopup = popup;
        getNativeWindow().addUiWindow(popup);
    }

    void WorkbenchWindow::closeZoomPopup() {
        if (const auto popup = zoomPopup.lock()) {
            popup->close();
        }
        zoomPopup.reset();
    }
    bool WorkbenchWindow::onTextInput(const std::string &text) { return nameFilter.input(*this, text); }

    void WorkbenchWindow::onUnhandledTextInput(const std::string &text) { onTextInput(text); }
}
