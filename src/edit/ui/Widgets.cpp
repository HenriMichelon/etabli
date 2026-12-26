module etabli.edit.ui.widgets;

namespace etabli::edit {
    std::shared_ptr<ui::IconSVG> Widgets::createIcon(const std::string &iconName) const {
        const auto icon = std::make_shared<ui::IconSVG>(ETABLI_EDIT_ICON_DIR "/" + iconName, theme.ICON_STROKE_WIDTH);
        icon->setScale(theme.ICON_SCALE);
        return icon;
    }

    std::shared_ptr<ui::IconSVG> Widgets::addIcon(
        ui::Widget &parent,
        const std::string &iconName) const {
        return parent.add(createIcon(iconName), ui::Alignment::FILL);
    }

    std::shared_ptr<ui::Button> Widgets::addIconButton(
        ui::Widget &parent,
        const std::string &iconName,
        const ui::Alignment alignment) const {
        const auto button = parent.create<ui::Button>(alignment);
        addIcon(*button, iconName);
        return button;
    }
}
