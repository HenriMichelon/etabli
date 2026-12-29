module etabli.app.category_window;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.resources.unique;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.value_select;
import etabli.utils;
import etabli.window_event;
import etabli.app.events;
import etabli.app.theme;
import etabli.app.tool_catalog;

namespace etabli {
    CategoryWindow::CategoryWindow(
        DesktopEntry category,
        std::span<const DesktopEntry> entries,
        Rect workspace,
        Rect initialRect,
        const theme::Theme &appearance)
        : FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T(category.label),
                  .initialRect = initialRect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance.createCategoryWindowStyle(getResourceDirectory() / "icons")},
          appearance{appearance},
          category{std::move(category)},
          iconResource{appearance.getDesktopIconResource()} {
        for (const auto &entry : entries) {
            if (entry.category == this->category.id) {
                tools.push_back(entry);
            }
        }
    }

    void CategoryWindow::onAttach() {
        FloatingWindow::onAttach();
        scrollBar = getSideRail().create<ui::VScrollBar>(ui::Alignment::FILL);
        scrollBar->setTabStop(false);
        scrollBar->setResources(
            appearance.getCategoryScrollTrackResource(),
            appearance.getCategoryScrollThumbResource());
        subscribe(ui::UIEvent::OnValueChange, scrollBar->id, [this](const auto &) { layoutIcons(); });
        layoutIcons();
    }

    void CategoryWindow::onDetach() {
        scrollBar.reset();
        columns = 0;
        visibleRows = 0;
        firstRow = 0;
        FloatingWindow::onDetach();
    }

    void CategoryWindow::onResize() { layoutIcons(); }

    bool CategoryWindow::onMouseDown(
        MouseButton button,
        float x,
        float y) {
        if (button == MouseButton::wheel) {
            scrollBar->setValue(scrollBar->getValue() - 1);
            return true;
        }
        return FloatingWindow::onMouseDown(button, x, y);
    }

    bool CategoryWindow::onMouseUp(
        MouseButton button,
        float,
        float) {
        if (button != MouseButton::wheel) {
            return false;
        }
        scrollBar->setValue(scrollBar->getValue() + 1);
        return true;
    }

    void CategoryWindow::layoutIcons() {
        if (!scrollBar) {
            return;
        }
        auto &iconGrid = getContent();
        const auto &layout = appearance.getLayout();
        const auto rowHeight = std::max(layout.categoryRowHeight, layout.desktopIconSize.height);
        const auto newColumns = static_cast<std::size_t>(
            std::max(1.0f, std::floor(iconGrid.getWidth() / (layout.desktopIconSize.width + 1))));
        const auto newVisibleRows = static_cast<std::size_t>(
            std::max(1.0f, std::floor(iconGrid.getHeight() / (rowHeight + 1))));
        const auto rowCount = (tools.size() + newColumns - 1) / newColumns;
        const auto maxFirstRow = rowCount - std::min(rowCount, newVisibleRows);
        scrollBar->setMax(static_cast<float>(maxFirstRow));
        const auto newFirstRow = std::min(maxFirstRow, static_cast<std::size_t>(std::round(scrollBar->getValue())));
        if (newColumns == columns && newVisibleRows == visibleRows && newFirstRow == firstRow) {
            return;
        }

        columns = newColumns;
        visibleRows = newVisibleRows;
        firstRow = newFirstRow;
        const auto hadIconFocus = std::dynamic_pointer_cast<ui::DesktopIcon>(getFocusedWidget()) != nullptr;
        iconGrid.removeAll();
        const auto iconDirectory = getResourceDirectory() / "icons";
        const auto glyphResource = appearance.getGlyphResource();
        for (auto rowIndex = firstRow; rowIndex < std::min(rowCount, firstRow + visibleRows); ++rowIndex) {
            const auto row = iconGrid.create<ui::Panel>(ui::Alignment::TOP);
            row->setDrawBackground(false);
            row->setHeight(rowHeight);
            const auto start = rowIndex * columns;
            for (auto index = start; index < std::min(tools.size(), start + columns); ++index) {
                const auto &entry = tools[index];
                const auto icon = row->create<ui::DesktopIcon>(iconResource, ui::Alignment::LEFTTOP);
                icon->setPadding(layout.iconPadding);
                icon->setContent(_T(entry.label), (iconDirectory / entry.icon).string(), glyphResource);
                icon->subscribe(ui::DesktopIcon::ACTIVATED, icon->id, [kind = entry.kind, id = entry.id](const auto &) {
                    const auto &request = kind == DesktopEntryKind::TOOL ? LAUNCH_TOOL : OPEN_CATEGORY;
                    ctx().events.push(request, id);
                });
            }
        }
        if (hadIconFocus) {
            focusNextWidget();
        }
    }
}
