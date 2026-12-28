module etabli.edit.ui.widgets;

import std;
import etabli.edit.ui.theme;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.tab_container;
import etabli.ui.text;

import etabli.utils;

namespace etabli::edit {
    std::shared_ptr<ui::TabContainer> Widgets::addPanelTabs(ui::Widget &parent) const {
        const auto tabs = parent.create<ui::TabContainer>(ui::Alignment::FILL);
        tabs->setResources("");
        tabs->setTabBarHeight(Theme::DEBUG_TAB_HEIGHT);
        return tabs;
    }

    std::shared_ptr<ui::Widget> Widgets::addPanelToolbar(
        ui::Widget &parent,
        const bool drawBackground) const {
        const auto bar = parent.create<ui::Panel>(ui::Alignment::TOP);
        bar->setSize(VECTOR_2D_SCREEN_SIZE, PANEL_TOOLBAR_HEIGHT);
        bar->setDrawBackground(drawBackground);
        bar->setPadding(theme.COMPACT_PADDING);
        return bar;
    }

    std::shared_ptr<ui::IconSVG> Widgets::createIcon(const std::string &iconName) const {
        const auto path = (getResourceDirectory() / "icons" / iconName).generic_u8string();
        const auto icon = std::make_shared<ui::IconSVG>(std::string{path.begin(), path.end()}, theme.ICON_STROKE_WIDTH);
        icon->setSize(ICON_SIZE, ICON_SIZE);
        icon->setScale(theme.ICON_SCALE);
        return icon;
    }

    std::shared_ptr<ui::IconSVG> Widgets::addIcon(
        ui::Widget &parent,
        const std::string &iconName) const {
        return parent.add(createIcon(iconName), ui::Alignment::FILL);
    }

    std::shared_ptr<ui::Button> Widgets::createIconButton(const std::string &iconName) const {
        const auto button = std::make_shared<ui::Button>();
        button->setSize(ICON_SIZE, ICON_SIZE);
        addIcon(*button, iconName);
        return button;
    }

    std::shared_ptr<ui::DropDownList> Widgets::addToolbarSelector(
        ui::Widget &parent,
        ui::Alignment alignment) const {
        auto selector = parent.create<ui::DropDownList>(alignment);
        selector->setSize(Theme::TOOLBAR_SELECTOR_WIDTH / parent.getAspectRatio(), ICON_SIZE);
        return selector;
    }

    std::shared_ptr<ui::Widget> Widgets::addSettingsRow(
        ui::Widget &parent,
        const std::string &label) const {
        const auto row = parent.create<ui::Widget>(ui::Alignment::TOP);
        row->setSize(VECTOR_2D_SCREEN_SIZE, Theme::SETTINGS_FIELD_HEIGHT);
        const auto text = row->create<ui::Text>(ui::Alignment::LEFT, label);
        text->setSize(Theme::SETTINGS_LABEL_WIDTH, Theme::SETTINGS_FIELD_HEIGHT);
        return row;
    }

    std::shared_ptr<ui::Button> Widgets::addIconButton(
        ui::Widget &parent,
        const std::string &iconName,
        const ui::Alignment alignment) const {
        const auto button = parent.create<ui::Button>(alignment);
        button->setSize(ICON_SIZE, ICON_SIZE);
        addIcon(*button, iconName);
        return button;
    }
}
