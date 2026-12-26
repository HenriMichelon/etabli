module etabli.edit.ui.panel.bottom;

import etabli.context;
import etabli.edit.events;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.widgets;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.tab_bar;
import etabli.window_event;

namespace etabli::edit {
    BottomPanel::BottomPanel(
        const Rect &rect,
        const Theme &theme,
        ui::TooltipManager &tooltips)
        : DockedPanel{
              rect,
              theme,
              {},
              RESIZEABLE_TOP},
          tooltips{tooltips},
          expandedHeight{rect.height} {
        setMinimumSize(getMinimumWidth(), MIN_EXPANDED_HEIGHT);
    }

    void BottomPanel::onAttach() {
        DockedPanel::onAttach();
        tabs = std::make_shared<ui::TabContainer>();
        setContent(tabs);
        tabs->setResources("");
        tabs->setTabBarHeight(TAB_HEIGHT);

        const Widgets widgets{theme};
        const auto tabBar = tabs->getTabBar();
        const auto toggle = tabBar->create<ui::Button>(ui::Alignment::RIGHTCENTER);
        toggle->setSize(27.0f, 27.0f);
        toggleIcon = widgets.addIcon(*toggle, "arrow-down.svg");
        tooltips.add(toggle, [this] { return _T(collapsed ? "bottom_panel_expand" : "bottom_panel_collapse"); });
        subscribe(ui::UIEvent::OnClick, toggle->id, [target = id](const auto &) {
            ctx().events.push(TOGGLE_BOTTOM_PANEL, target);
        });
        subscribe(TOGGLE_BOTTOM_PANEL, id, [this](const auto &) { setCollapsed(!collapsed); });

        const auto logs = std::make_shared<LogPanel>(theme, tooltips);
        const auto logIcon = widgets.createIcon("logs.svg");
        logIcon->setSize(27.0f, 27.0f);
        unreadMarker = std::make_shared<ui::Text>("•");
        unreadMarker->setConsumeMouseEvent(false);
        tabs->addTab(logIcon, logs, "", nullptr, unreadMarker);
        unreadMarker->setVisible(false);
        tooltips.add(logIcon, _T("log_tab"), false);
        logs->setOnHiddenLine([marker = unreadMarker] { marker->setVisible(true); });

        subscribe(ui::UIEvent::OnMouseDown, tabBar->id, [this, tabBar](const auto &event) {
            const auto &[button, x, y] = event.payload;
            if (collapsed && button == MouseButton::left && tabBar->getTabAt(x, y) != ui::TabBar::NO_TAB) {
                ctx().events.push(TOGGLE_BOTTOM_PANEL, id);
            }
        });
    }

    void BottomPanel::onDetach() {
        tabs.reset();
        toggleIcon.reset();
        unreadMarker.reset();
        DockedPanel::onDetach();
    }

    void BottomPanel::setCollapsed(const bool collapse) {
        collapsed = collapse;
        const auto pages = tabs->getContentArea();
        if (collapsed) {
            expandedHeight = getHeight();
            for (auto *widget = getFocusedWidget().get(); widget != nullptr; widget = widget->getParent()) {
                if (widget == pages.get()) {
                    clearFocusedWidget();
                    break;
                }
            }
        }

        const auto minimumHeight = collapsed ? TAB_HEIGHT + RESIZE_GRIP_SIZE + 4.0f * theme.COMPACT_PADDING +
                                                   2.0f * getWidget().getVBorder() + 1.0f
                                             : MIN_EXPANDED_HEIGHT;
        setMinimumSize(getMinimumWidth(), minimumHeight);
        setResizeableBorders(collapsed ? RESIZEABLE_NONE : RESIZEABLE_TOP);
        setHeight(collapsed ? minimumHeight : expandedHeight);
        pages->setVisible(!collapsed);
        if (!collapsed) {
            unreadMarker->setVisible(false);
        }
        toggleIcon->setSVG(
            ETABLI_EDIT_ICON_DIR "/" + std::string{collapsed ? "arrow-up.svg" : "arrow-down.svg"},
            theme.ICON_STROKE_WIDTH);
    }
}
