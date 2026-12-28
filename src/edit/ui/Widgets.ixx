export module etabli.edit.ui.widgets;

import std;
import etabli.ui.drop_down_list;
import etabli.edit.ui.theme;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.icon_svg;
import etabli.ui.tab_container;

export namespace etabli::edit {
    class Widgets {
    public:
        static constexpr float ICON_SIZE{22.0f};

        Widgets(const Theme &theme) : theme{theme} {}

        std::shared_ptr<ui::TabContainer> addPanelTabs(ui::Widget &parent) const;
        std::shared_ptr<ui::Widget> addPanelToolbar(
            ui::Widget &parent,
            bool drawBackground = false) const;
        std::shared_ptr<ui::IconSVG> createIcon(const std::string &iconName) const;
        std::shared_ptr<ui::IconSVG> addIcon(
            ui::Widget &parent,
            const std::string &iconName) const;
        std::shared_ptr<ui::Button> createIconButton(const std::string &iconName) const;
        std::shared_ptr<ui::DropDownList> addToolbarSelector(
            ui::Widget &parent,
            ui::Alignment alignment) const;
        std::shared_ptr<ui::Widget> addSettingsRow(
            ui::Widget &parent,
            const std::string &label) const;

        std::shared_ptr<ui::Button> addIconButton(
            ui::Widget &parent,
            const std::string &iconName,
            ui::Alignment alignment) const;

    private:
        static constexpr float PANEL_TOOLBAR_HEIGHT{30.0f};
        const Theme &theme;
    };
}
