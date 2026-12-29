export module etabli.app.category_window;

import std;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.icon_svg;
import etabli.ui.table;
import etabli.ui.icon_grid;
import etabli.ui.ruler_popup;
import etabli.window_event;
import etabli.app.theme;
import etabli.app.tool_catalog;

export namespace etabli {
    class CategoryWindow final : public ui::FloatingWindow {
    public:
        CategoryWindow(
            DesktopEntry category,
            std::span<const DesktopEntry> entries,
            Rect workspace,
            Rect initialRect,
            bool listView,
            float zoom,
            const theme::Theme &appearance);

        float getZoom() const { return zoom; }
        bool isListView() const { return listView; }
        std::string_view getCategoryId() const { return category.id; }

        void onAttach() override;
        void onDetach() override;
        bool onKeyDown(KeyCode key) override;

    private:
        const theme::Theme &appearance;
        DesktopEntry category;
        std::vector<DesktopEntry> tools;
        std::shared_ptr<ui::IconGrid> iconGrid;
        std::shared_ptr<ui::Table> table;
        std::shared_ptr<ui::Button> viewButton;
        std::shared_ptr<ui::Button> zoomButton;
        std::weak_ptr<ui::RulerPopup> zoomPopup;
        float zoom{1.0f};
        std::shared_ptr<ui::IconSVG> viewGlyph;
        bool listView{};

        ui::Widget &activeView() const;
        int32 getSelectedIndex() const;
        void showEntries(int32 selection);
        void toggleView();
        void applyZoom();
        void toggleZoomPopup();
        void closeZoomPopup();
        void sortEntries(ui::Table::SortOrder order);

        void activate(const DesktopEntry &entry);
    };
}
