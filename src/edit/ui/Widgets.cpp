module etabli.edit.ui.widgets;

import etabli.renderers.vector_2d;

namespace etabli::edit {
    std::shared_ptr<ui::Widget> Widgets::addPanelToolbar(ui::Widget &parent) const {
        const auto bar = parent.create<ui::Widget>(ui::Alignment::TOP);
        bar->setSize(VECTOR_2D_SCREEN_SIZE, PANEL_TOOLBAR_HEIGHT);
        bar->setDrawBackground(false);
        bar->setPadding(theme.COMPACT_PADDING);
        return bar;
    }

    std::shared_ptr<ui::IconSVG> Widgets::createIcon(const std::string &iconName) const {
        const auto icon = std::make_shared<ui::IconSVG>(ETABLI_EDIT_ICON_DIR "/" + iconName, theme.ICON_STROKE_WIDTH);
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
