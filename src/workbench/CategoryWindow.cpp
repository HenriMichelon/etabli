module etabli.workbench.category_window;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.text;
import etabli.ui.value_select;
import etabli.utils;
import etabli.window_event;
import etabli.workbench.desktop_icon;
import etabli.workbench.events;
import etabli.workbench.theme;
import etabli.workbench.tool_catalog;

namespace etabli::workbench {
    CategoryWindow::CategoryWindow(
        DesktopEntry category,
        std::span<const DesktopEntry> entries,
        Rect workspace,
        Rect initialRect)
        : Window{initialRect},
          category{category},
          workspace{workspace} {
        setMinimumSize(theme::CATEGORY_MIN_WIDTH, theme::CATEGORY_MIN_HEIGHT);
        setMaximumSize(workspace.width, workspace.height);
        for (const auto &entry : entries) {
            if (entry.kind == DesktopEntryKind::TOOL && entry.category == category.id) {
                tools.push_back(entry);
            }
        }
    }

    void CategoryWindow::onAttach() {
        setWidget(std::make_shared<ui::Box>(), std::string{theme::CATEGORY_FRAME_RESOURCE}, theme::CATEGORY_BORDER);

        const auto bar = create<ui::Box>(theme::TITLE_BAR_RESOURCE, ui::Alignment::TOP);
        bar->setPadding(theme::TITLE_BAR_PADDING);
        const auto closeButton = bar->create<ui::Button>(
            std::string{theme::QUIT_BUTTON_RESOURCE},
            ui::Alignment::LEFTCENTER);
        closeButton->setTabStop(false);
        closeButton->create<ui::IconSVG>(
            std::string{theme::QUIT_ICON_RESOURCE},
            ui::Alignment::CENTER,
            (getResourceDirectory() / "icons" / "workbench-quit.svg").string());
        caption = bar->create<ui::Text>(ui::Alignment::LEFTCENTER, _T(category.label));
        caption->setTextColor(theme::CATEGORY_TITLE_INACTIVE);
        subscribe(ui::UIEvent::OnClick, closeButton->id, [this](const auto &) { requestClose(); });
        subscribe(ui::UIEvent::OnKeyDown, closeButton->id, [this](const auto &event) {
            if (event.payload.key == KeyCode::enter) {
                requestClose();
            }
        });

        const auto body = create<ui::Panel>(ui::Alignment::FILL);
        body->setDrawBackground(false);
        scrollBar = body->create<ui::VScrollBar>(
            std::format("width={}", theme::CATEGORY_SCROLL_WIDTH),
            ui::Alignment::RIGHT);
        scrollBar->setTabStop(false);
        scrollBar->setResources({}, {});
        iconGrid = body->create<ui::Panel>(ui::Alignment::FILL);
        iconGrid->setDrawBackground(false);
        subscribe(ui::UIEvent::OnValueChange, scrollBar->id, [this](const auto &) { layoutIcons(); });

        const auto windowId = getNativeWindow().id;
        subscribe(ui::UIEvent::OnMouseMove, windowId, [this](const auto &event) {
            if (drag) {
                updateDrag(event.payload.x, event.payload.y);
            }
        });
        subscribe(ui::UIEvent::OnMouseUp, windowId, [this](const auto &event) {
            if (drag) {
                updateDrag(event.payload.x, event.payload.y);
                drag.reset();
            }
        });
        layoutIcons();
    }

    void CategoryWindow::onResize() { layoutIcons(); }

    void CategoryWindow::onGotFocus() {
        caption->setTextColor(theme::CATEGORY_TITLE_ACTIVE);
        ctx().events.push(ACTIVATE_CATEGORY, std::string{category.id});
    }

    void CategoryWindow::onLostFocus() {
        drag.reset();
        caption->setTextColor(theme::CATEGORY_TITLE_INACTIVE);
    }

    bool CategoryWindow::onKeyDown(KeyCode key) {
        if (key != KeyCode::escape) {
            return false;
        }
        requestClose();
        return true;
    }

    bool CategoryWindow::onMouseDown(
        MouseButton button,
        float x,
        float y) {
        if (button == MouseButton::wheel) {
            scrollBar->setValue(scrollBar->getValue() - 1);
            return true;
        }
        if (button != MouseButton::left) {
            return false;
        }

        const auto edges = getResizeEdges(x, y);
        if (edges == RESIZEABLE_NONE && y < getHeight() - theme::CATEGORY_BORDER - theme::TITLE_BAR_HEIGHT) {
            return false;
        }
        const auto rect = getRect();
        drag = CategoryDrag{rect, {rect.x + x, rect.y + y}, edges};
        return true;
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

    void CategoryWindow::requestClose() const { ctx().events.push(CLOSE_CATEGORY, std::string{category.id}); }

    void CategoryWindow::layoutIcons() {
        if (!iconGrid) {
            return;
        }
        const auto newColumns = static_cast<std::size_t>(
            std::max(1.0f, std::floor(iconGrid->getWidth() / (theme::ICON_WIDTH + 1))));
        const auto newVisibleRows = static_cast<std::size_t>(
            std::max(1.0f, std::floor(iconGrid->getHeight() / (theme::CATEGORY_ROW_HEIGHT + 1))));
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
        const auto hadIconFocus = std::dynamic_pointer_cast<DesktopIcon>(getFocusedWidget()) != nullptr;
        iconGrid->removeAll();
        const auto iconDirectory = getResourceDirectory() / "icons";
        for (auto rowIndex = firstRow; rowIndex < std::min(rowCount, firstRow + visibleRows); ++rowIndex) {
            const auto row = iconGrid->create<ui::Panel>(ui::Alignment::TOP);
            row->setDrawBackground(false);
            row->setHeight(theme::CATEGORY_ROW_HEIGHT);
            const auto start = rowIndex * columns;
            for (auto index = start; index < std::min(tools.size(), start + columns); ++index) {
                const auto &entry = tools[index];
                const auto icon = row->create<DesktopIcon>(theme::DESKTOP_ICON_RESOURCE, ui::Alignment::LEFTTOP);
                icon->setContent(_T(entry.label), (iconDirectory / entry.icon).string());
                icon->subscribe(DESKTOP_ICON_ACTIVATED, icon->id, [toolId = entry.id](const auto &) {
                    ctx().events.push(LAUNCH_TOOL, std::string{toolId});
                });
            }
        }
        if (hadIconFocus) {
            focusNextWidget();
        }
    }

    uint32 CategoryWindow::getResizeEdges(
        float x,
        float y) const {
        uint32 edges = RESIZEABLE_NONE;
        if (x < theme::CATEGORY_BORDER) {
            edges |= RESIZEABLE_LEFT;
        } else if (x >= getWidth() - theme::CATEGORY_BORDER) {
            edges |= RESIZEABLE_RIGHT;
        }
        if (y < theme::CATEGORY_BORDER) {
            edges |= RESIZEABLE_BOTTOM;
        } else if (y >= getHeight() - theme::CATEGORY_BORDER) {
            edges |= RESIZEABLE_TOP;
        }
        return edges;
    }

    void CategoryWindow::updateDrag(
        float x,
        float y) {
        const auto &start = drag->initialRect;
        const auto dx = x - drag->pointer.x;
        const auto dy = y - drag->pointer.y;
        const auto maxX = workspace.x + workspace.width;
        const auto maxY = workspace.y + workspace.height;
        if (drag->edges == RESIZEABLE_NONE) {
            setPos(
                std::clamp(start.x + dx, workspace.x, maxX - start.width),
                std::clamp(start.y + dy, workspace.y, maxY - start.height));
            return;
        }

        auto left = start.x;
        auto right = start.x + start.width;
        auto bottom = start.y;
        auto top = start.y + start.height;
        if (drag->edges & RESIZEABLE_LEFT) {
            left = std::clamp(start.x + dx, workspace.x, right - getMinimumWidth());
        } else if (drag->edges & RESIZEABLE_RIGHT) {
            right = std::clamp(right + dx, left + getMinimumWidth(), maxX);
        }
        if (drag->edges & RESIZEABLE_BOTTOM) {
            bottom = std::clamp(start.y + dy, workspace.y, top - getMinimumHeight());
        } else if (drag->edges & RESIZEABLE_TOP) {
            top = std::clamp(top + dy, bottom + getMinimumHeight(), maxY);
        }
        setRect({left, bottom, right - left, top - bottom});
    }
}
