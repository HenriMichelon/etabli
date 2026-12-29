module etabli.app.category_window;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.grid;
import etabli.ui.icon;
import etabli.ui.icon_svg;
import etabli.ui.icon_grid;
import etabli.ui.panel;
import etabli.ui.ruler_popup;
import etabli.ui.scroll_bar;
import etabli.resources.font;
import etabli.ui.table;
import etabli.ui.text;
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
        bool listView,
        float zoom,
        const theme::Theme &appearance)
        : FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T(category.label),
                  .initialRect = initialRect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance.createWorkbenchWindowStyle(getResourceDirectory() / "icons")},
          appearance{appearance},
          category{std::move(category)},
          zoom{std::clamp(
              zoom,
              theme::Theme::MIN_ICON_ZOOM_PERCENT / 100.0f,
              theme::Theme::MAX_ICON_ZOOM_PERCENT / 100.0f)},
          listView{listView} {
        for (const auto &entry : entries) {
            if (entry.category == this->category.id) {
                tools.push_back(entry);
            }
        }
    }

    void CategoryWindow::onAttach() {
        FloatingWindow::onAttach();
        const auto iconDirectory = getResourceDirectory() / "icons";
        zoomButton = std::make_shared<ui::Button>();
        addTitleAction(zoomButton, appearance.getTitleActionButtonResource());
        viewButton = std::make_shared<ui::Button>();
        addTitleAction(viewButton, appearance.getTitleActionButtonResource());
        viewButton->setName(_T(listView ? "etabli_show_icons" : "etabli_show_list"));
        viewGlyph = viewButton->create<ui::IconSVG>(
            appearance.getTitleActionIconResource(),
            ui::Alignment::CENTER,
            (iconDirectory / (listView ? "view-icons.svg" : "view-list.svg")).string(),
            appearance.getIconStrokeWidth());
        viewGlyph->setScale(appearance.getIconScale());
        subscribe(ui::UIEvent::OnClick, viewButton->id, [this](const auto &) { toggleView(); });
        subscribe(ui::UIEvent::OnKeyDown, viewButton->id, [this](const auto &event) {
            if (event.payload.key == KeyCode::enter || event.payload.key == KeyCode::keypadEnter) {
                toggleView();
            }
        });

        auto &content = getContent();
        content.skipInvisibleChildren(true);
        zoomButton->setName(_T("etabli_zoom"));
        const auto zoomGlyph = zoomButton->create<ui::IconSVG>(
            appearance.getTitleActionIconResource(),
            ui::Alignment::CENTER,
            (getResourceDirectory() / "icons" / "zoom.svg").string(),
            0.0f);
        zoomGlyph->setScale(appearance.getIconScale());
        subscribe(ui::UIEvent::OnClick, zoomButton->id, [this](const auto &) { toggleZoomPopup(); });
        subscribe(ui::UIEvent::OnKeyDown, zoomButton->id, [this](const auto &event) {
            if (event.payload.key == KeyCode::enter || event.payload.key == KeyCode::keypadEnter) {
                toggleZoomPopup();
            }
        });
        iconGrid = content.create<ui::IconGrid>(
            ui::Alignment::FILL,
            appearance.createWorkbenchIconGridStyle(),
            getScrollBar());
        table = content.create<ui::Table>(
            ui::Alignment::FILL,
            appearance.getDirectorySelectionResource(),
            getScrollBar());
        table->setFont(appearance.getListFont());
        table->getGrid()->setDrawBackground(false);
        table->addColumn(_T("etabli_column_name"));
        table->setVisible(listView);
        iconGrid->setVisible(!listView);
        applyZoom();

        const auto connect = [this](const ui::Widget &view) {
            subscribe(ui::UIEvent::OnDoubleClickItem, view.id, [this](const auto &event) {
                if (event.payload.item) {
                    activate(event.payload.item->template getUserData<DesktopEntry>());
                }
            });
        };
        connect(*iconGrid);
        connect(*table);

        subscribe(ui::UIEvent::OnSortColumn, table->id, [this](const auto &event) {
            sortEntries(static_cast<ui::Table::SortOrder>(event.payload.order));
        });
        showEntries(tools.empty() ? ui::IconGrid::NO_ITEM : 0);
    }

    void CategoryWindow::onDetach() {
        viewGlyph.reset();
        closeZoomPopup();
        zoomButton.reset();
        viewButton.reset();
        table.reset();
        iconGrid.reset();
        FloatingWindow::onDetach();
    }

    ui::Widget &CategoryWindow::activeView() const {
        if (listView) {
            return *table;
        }
        return *iconGrid;
    }

    int32 CategoryWindow::getSelectedIndex() const {
        return listView ? table->getSelectedRow() : iconGrid->getSelectedIndex();
    }

    void CategoryWindow::showEntries(int32 selection) {
        if (listView) {
            table->setRowModel(
                static_cast<int32>(tools.size()),
                [this](int32 row, int32) {
                    const auto &entry = tools[row];
                    const auto name = std::make_shared<ui::Text>(_T(entry.label));
                    name->setUserData(entry);
                    return name;
                },
                selection);
            return;
        }

        const auto iconDirectory = getResourceDirectory() / "icons";
        std::vector<ui::IconGridItem> items;
        items.reserve(tools.size());
        for (const auto &entry : tools) {
            items.push_back({_T(entry.label), (iconDirectory / entry.icon).string(), entry});
        }
        iconGrid->setItems(std::move(items), selection);
    }

    void CategoryWindow::applyZoom() {
        iconGrid->setZoom(zoom);
        table->setFontScale(appearance.getFontScale() * zoom);
        table->setDefaultRowHeight(appearance.getLayout().statusBarHeight * zoom);
    }

    void CategoryWindow::toggleZoomPopup() {
        if (!zoomPopup.expired()) {
            closeZoomPopup();
            return;
        }

        const auto &button = zoomButton->getRect();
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
                    auto &window = static_cast<CategoryWindow &>(*owner);
                    const auto factor = value / 100.0f;
                    if (window.zoom != factor) {
                        window.zoom = factor;
                        window.applyZoom();
                        ctx().events.push(CATEGORY_VIEW_CHANGED, window.id);
                    }
                }
            });
        popup->inheritStyle(*this);
        zoomPopup = popup;
        getNativeWindow().addUiWindow(popup);
    }

    void CategoryWindow::closeZoomPopup() {
        if (const auto popup = zoomPopup.lock()) {
            popup->close();
        }
        zoomPopup.reset();
    }

    void CategoryWindow::toggleView() {
        const auto selection = getSelectedIndex();
        activeView().setVisible(false);
        listView = !listView;
        closeZoomPopup();
        const auto iconDirectory = getResourceDirectory() / "icons";
        viewButton->setName(_T(listView ? "etabli_show_icons" : "etabli_show_list"));
        viewGlyph->setSVG(
            (iconDirectory / (listView ? "view-icons.svg" : "view-list.svg")).string(),
            appearance.getIconStrokeWidth());
        getScrollBar()->setValue(0);
        activeView().setVisible(true);
        showEntries(selection);
        activeView().setFocus();
        ctx().events.push(CATEGORY_VIEW_CHANGED, id);
    }

    void CategoryWindow::sortEntries(ui::Table::SortOrder order) {
        if (order == ui::Table::SortOrder::NONE) {
            return;
        }
        const auto selection = getSelectedIndex();
        const auto selectedId = selection >= 0 ? tools[selection].id : std::string{};
        std::ranges::stable_sort(tools, [order](const auto &left, const auto &right) {
            const auto leftName = _T(left.label);
            const auto rightName = _T(right.label);
            return order == ui::Table::SortOrder::ASCENDING ? leftName < rightName : rightName < leftName;
        });
        const auto selected = std::ranges::find(tools, selectedId, &DesktopEntry::id);
        showEntries(selected == tools.end() ? ui::Table::NO_ROW : static_cast<int32>(selected - tools.begin()));
    }

    bool CategoryWindow::onKeyDown(KeyCode key) {
        if (getFocusedWidget().get() == &activeView() && (key == KeyCode::enter || key == KeyCode::keypadEnter)) {
            const auto selected = getSelectedIndex();
            if (selected >= 0) {
                activate(tools[selected]);
                return true;
            }
        }
        return FloatingWindow::onKeyDown(key);
    }

    void CategoryWindow::activate(const DesktopEntry &entry) {
        const auto &request = entry.kind == DesktopEntryKind::TOOL ? LAUNCH_TOOL : OPEN_CATEGORY;
        ctx().events.push(request, entry.id);
    }
}
