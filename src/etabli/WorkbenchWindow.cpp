module etabli.app.workbench_window;

import std;
import etabli.app.theme;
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
import etabli.ui.check_box;
import etabli.ui.check_widget;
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
    WorkbenchWindow::WorkbenchWindow(
        ui::FloatingWindowConfiguration configuration,
        const theme::Theme &appearance,
        bool listView,
        float zoom,
        bool showHiddenFiles)
        : FloatingWindow{
              std::move(configuration),
              appearance.createWorkbenchWindowStyle(getResourceDirectory() / "icons")},
          appearance{appearance},
          listView{listView},
          zoom{clampZoom(zoom)},
          showHiddenFiles{showHiddenFiles} {}

    float WorkbenchWindow::clampZoom(float factor) {
        return std::clamp(
            factor,
            theme::Theme::MIN_ICON_ZOOM_PERCENT / 100.0f,
            theme::Theme::MAX_ICON_ZOOM_PERCENT / 100.0f);
    }

    void WorkbenchWindow::onAttach() {
        FloatingWindow::onAttach();
        subscribe(MainLoop::PROCESS, [this](const auto &) { updateDecorationSummary(); });
        auto &content = getContent();
        if (usesNativeFrame() &&
            getNativeWindow().setDecorationActions(
                listView,
                [self = weak_from_this()](WindowDecorationAction action, int x) {
                    const auto owner = self.lock();
                    if (!owner || !owner->isAttached()) {
                        return;
                    }
                    auto &window = static_cast<WorkbenchWindow &>(*owner);
                    const auto height = window.appearance.getSettingsFieldHeight();
                    const auto clientWidth = std::max(1, window.getNativeWindow().getClientSize().width);
                    window.decorationActionAnchor = {
                        static_cast<float>(x) * window.getWidth() / static_cast<float>(clientWidth),
                        window.getHeight(),
                        height,
                        height};
                    switch (action) {
                    case WindowDecorationAction::preferences:
                        window.openPreferencesPopup();
                        break;
                    case WindowDecorationAction::zoom:
                        window.toggleZoomPopup();
                        break;
                    case WindowDecorationAction::toggleView:
                        window.toggleView();
                        break;
                    }
                })) {
            nameFilter.attach(*this, content, appearance.getSettingsFieldHeight(), [this] { onNameFilterChanged(); });
            return;
        }
        std::shared_ptr<ui::Box> toolbar;
        if (usesNativeFrame()) {
            toolbar = content.create<ui::Box>(
                std::format("height={}", appearance.getSettingsFieldHeight()),
                ui::Alignment::TOP);
            toolbar->setDrawBackground(false);
        }
        nameFilter.attach(*this, content, appearance.getSettingsFieldHeight(), [this] { onNameFilterChanged(); });
        const auto addAction = [this, &toolbar](const std::shared_ptr<ui::Button> &button) {
            const auto resource = appearance.getTitleActionButtonResource();
            if (toolbar) {
                toolbar->addAfter(button, nullptr, ui::Alignment::RIGHTCENTER, resource);
            } else {
                addTitleAction(button, resource);
            }
        };
        const auto iconDirectory = getResourceDirectory() / "icons";
        preferencesButton = std::make_shared<ui::Button>();
        addAction(preferencesButton);
        preferencesButton->setName(_T("etabli_window_preferences"));
        const auto preferencesGlyph = preferencesButton->create<ui::IconSVG>(
            appearance.getTitleActionIconResource(),
            ui::Alignment::CENTER,
            (iconDirectory / "window-preferences.svg").string(),
            0.0f);
        zoomButton = std::make_shared<ui::Button>();
        addAction(zoomButton);
        viewButton = std::make_shared<ui::Button>();
        addAction(viewButton);
        viewGlyph = viewButton->create<ui::IconSVG>(
            appearance.getTitleActionIconResource(),
            ui::Alignment::CENTER,
            (iconDirectory / (listView ? "view-icons.svg" : "view-list.svg")).string(),
            appearance.getIconStrokeWidth());
        viewButton->setName(_T(listView ? "etabli_show_icons" : "etabli_show_list"));
        zoomButton->setName(_T("etabli_zoom"));
        const auto zoomGlyph = zoomButton->create<ui::IconSVG>(
            appearance.getTitleActionIconResource(),
            ui::Alignment::CENTER,
            (iconDirectory / "zoom.svg").string(),
            0.0f);
        if (usesNativeFrame()) {
            preferencesGlyph->setScale(appearance.getIconScale());
            viewGlyph->setScale(appearance.getIconScale());
            zoomGlyph->setScale(appearance.getIconScale());
        }
        sizeTitleActionIcon(preferencesGlyph);
        sizeTitleActionIcon(viewGlyph);
        sizeTitleActionIcon(zoomGlyph);

        const auto connect = [this](const ui::Button &button, auto action) {
            subscribe(ui::UIEvent::OnClick, button.id, [this, action](const auto &) { (this->*action)(); });
        };
        connect(*viewButton, &WorkbenchWindow::toggleView);
        connect(*zoomButton, &WorkbenchWindow::toggleZoomPopup);
        connect(*preferencesButton, &WorkbenchWindow::openPreferencesPopup);
    }

    std::string WorkbenchWindow::formatFileSize(std::uintmax_t bytes) {
        constexpr std::array units{
            "etabli_bytes",
            "etabli_kibibytes",
            "etabli_mebibytes",
            "etabli_gibibytes",
            "etabli_tebibytes",
            "etabli_pebibytes",
            "etabli_exbibytes"};
        constexpr double unitSize = 1024.0;
        if (bytes < 1024) {
            return std::format("{} {}", bytes, _T(units.front()));
        }

        auto size = static_cast<double>(bytes);
        std::size_t unit = 0;
        while (size >= unitSize && unit + 1 < units.size()) {
            size /= unitSize;
            ++unit;
        }

        auto tenths = static_cast<std::uintmax_t>(std::round(size * 10));
        if (tenths == 10240 && unit + 1 < units.size()) {
            tenths = 10;
            ++unit;
        }
        if (tenths % 10 == 0) {
            return std::format("{} {}", tenths / 10, _T(units[unit]));
        }
        return std::format("{}{}{} {}", tenths / 10, _T("etabli_decimal_separator"), tenths % 10, _T(units[unit]));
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

    void WorkbenchWindow::createViews(bool multiSelection) {
        auto &content = getContent();
        iconGrid = content.create<ui::IconGrid>(
            ui::Alignment::FILL,
            appearance.createWorkbenchIconGridStyle(),
            getScrollBar());
        table = content.create<ui::Table>(
            ui::Alignment::FILL,
            appearance.getDirectorySelectionResource(),
            getScrollBar());
        iconGrid->setMultiSelectionEnabled(multiSelection);
        table->setMultiSelectionEnabled(multiSelection);
        table->setFont(appearance.getListFont());
        table->getGrid()->setDrawBackground(false);
        table->addColumn(_T("etabli_column_name"));
        table->setVisible(listView);
        iconGrid->setVisible(!listView);
        applyZoom();
    }

    void WorkbenchWindow::onGotFocus() {
        FloatingWindow::onGotFocus();
        if (iconGrid && table && !getFocusedWidget()) {
            activeView().setFocus();
        }
    }

    void WorkbenchWindow::onDetach() {
        if (usesNativeFrame() && !viewButton) {
            getNativeWindow().setDecorationActions(false, {});
        }
        decorationSummary.reset();
        nameFilter.detach();
        closeZoomPopup();
        if (const auto popup = preferencesPopup.lock()) {
            popup->close();
        }
        preferencesPopup.reset();
        preferencesButton.reset();
        viewGlyph.reset();
        zoomButton.reset();
        viewButton.reset();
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
        updateViewButton();
        getScrollBar()->setValue(0);
        activeView().setVisible(true);
        if (hadFocus) {
            activeView().setFocus();
        }
    }

    void WorkbenchWindow::updateViewButton() {
        if (!viewButton) {
            getNativeWindow().updateDecorationListView(listView);
            return;
        }
        viewButton->setName(_T(listView ? "etabli_show_icons" : "etabli_show_list"));
        viewGlyph->setSVG(
            (getResourceDirectory() / "icons" / (listView ? "view-icons.svg" : "view-list.svg")).string(),
            appearance.getIconStrokeWidth());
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

    bool WorkbenchWindow::onShortcutKey(const Key &key) {
        if (!iconGrid || !table || key.modifiers.ctrl || key.modifiers.alt || key.modifiers.super) {
            return false;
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
        const auto selected = getSelectedIndex();
        const auto next = key.modifiers.shift ? (selected <= 0 ? count - 1 : selected - 1) : (selected + 1) % count;
        view.setFocus();
        if (listView) {
            table->setSelectedRow(next);
        } else {
            iconGrid->setSelectedIndex(next);
        }
        return true;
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
        iconGrid->setZoom(zoom);
        table->setFontScale(appearance.getFontScale() * zoom);
        table->setDefaultRowHeight(appearance.getLayout().statusBarHeight * zoom);
    }

    void WorkbenchWindow::openPreferencesPopup() {
        closeZoomPopup();
        const auto &button = preferencesButton ? preferencesButton->getRect() : decorationActionAnchor;
        const auto &origin = getRect();
        const auto popup = std::make_shared<ui::PopupMenu>(
            Rect{origin.x + button.x, origin.y + button.y, 0, 0},
            [checked = showsHiddenFiles()](ui::MenuBox &menu) {
                const auto check = std::make_shared<ui::CheckBox>();
                menu.addItem(_T("etabli_hidden_file"), "", "", "", check);
                check->setState(checked ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
                menu.addSeparator();
                menu.addItem(_T("etabli_reset_window_preferences"));
            },
            [self = weak_from_this()](int32 index) {
                if (const auto owner = self.lock(); owner && owner->isAttached()) {
                    auto &window = static_cast<WorkbenchWindow &>(*owner);
                    if (index == 0) {
                        window.setShowHiddenFiles(!window.showsHiddenFiles());
                        window.onHiddenFilesChanged();
                    } else if (index == 1) {
                        const auto wasShowingHiddenFiles = window.showsHiddenFiles();
                        window.setShowHiddenFiles(false);
                        window.setZoom(1.0f);
                        if (window.isListView()) {
                            window.toggleView();
                        } else {
                            window.onZoomChanged();
                        }
                        if (wasShowingHiddenFiles) {
                            window.onHiddenFilesChanged();
                        }
                    }
                }
            });
        popup->inheritStyle(*this);
        preferencesPopup = popup;
        getNativeWindow().addUiWindow(popup);
    }

    void WorkbenchWindow::onHiddenFilesChanged() { onZoomChanged(); }

    void WorkbenchWindow::toggleZoomPopup() {
        if (!zoomPopup.expired()) {
            closeZoomPopup();
            return;
        }

        const auto &button = zoomButton ? zoomButton->getRect() : decorationActionAnchor;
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
                    const auto factor = value / 100.0f;
                    if (window.zoom != factor) {
                        window.setZoom(factor);
                        window.onZoomChanged();
                    }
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
