module etabli.app.trash_window;

import std;
import etabli.app.file_operations;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.app.workbench_window;
import etabli.geometry_2d;
import etabli.locale;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.icon_grid;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.table;
import etabli.ui.text;
import etabli.utils;

namespace etabli {
    TrashWindow::TrashWindow(
        Rect workspace,
        Rect initialRect,
        const theme::Theme &appearance,
        const WindowStateStore &windowStates,
        const std::optional<WindowState> &saved)
        : WorkbenchWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_trash_window"),
                  .initialRect = initialRect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getDirectoryMinimumWidth(),
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance,
              saved && saved->listView,
              saved ? saved->zoom : 1.0f,
              saved && saved->showHiddenFiles},
          windowStates{windowStates} {}

    void TrashWindow::onAttach() {
        WorkbenchWindow::onAttach();
        const auto button = std::make_shared<ui::Button>();
        addTitleAction(button, appearance.getTitleActionButtonResource());
        button->setName(_T("etabli_refresh"));
        const auto glyph = button->create<ui::IconSVG>(
            appearance.getTitleActionIconResource(),
            ui::Alignment::CENTER,
            (getResourceDirectory() / "icons" / "refresh.svg").string(),
            appearance.getIconStrokeWidth());
        glyph->setScale(appearance.getIconScale());
        subscribe(ui::UIEvent::OnClick, button->id, [this](const auto &) { refresh(); });
        subscribe(ui::FloatingWindow::OnGeometryCommitted, id, [this](const auto &) { saveState(); });
        status = getContent().create<ui::Text>(ui::Alignment::BOTTOM);
        createViews();
        refresh();
    }

    void TrashWindow::onDetach() {
        status.reset();
        WorkbenchWindow::onDetach();
    }

    void TrashWindow::refresh() {
        try {
            entries = listTrash(showsHiddenFiles());
            std::ranges::sort(entries);
            status->setVisible(false);
        } catch (const std::exception &) {
            entries.clear();
            status->setText(_T("etabli_trash_read_failed"));
            status->setVisible(true);
        }
        showEntries();
    }

    WindowState TrashWindow::getState() const { return {getRect(), isListView(), getZoom(), showsHiddenFiles()}; }

    void TrashWindow::saveState() const { windowStates.save({"trash", ""}, getState()); }

    void TrashWindow::showEntries() {
        if (isListView()) {
            table->setRowModel(static_cast<int32>(entries.size()), [this](int32 row, int32) {
                return std::make_shared<ui::Text>(entries[row]);
            });
            return;
        }
        const auto glyph = (getResourceDirectory() / "icons" / "etabli-file.svg").string();
        std::vector<ui::IconGridItem> items;
        items.reserve(entries.size());
        for (const auto &name : entries) {
            items.push_back({name, glyph, {}});
        }
        iconGrid->setItems(std::move(items));
    }

    void TrashWindow::toggleView() {
        setListView(!isListView());
        showEntries();
        activeView().setFocus();
        saveState();
    }

    void TrashWindow::onZoomChanged() { saveState(); }

    void TrashWindow::onHiddenFilesChanged() {
        refresh();
        saveState();
    }
}
