export module etabli.workbench.category_window;

import std;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.text;
import etabli.window_event;
import etabli.workbench.tool_catalog;

export namespace etabli::workbench {
    struct CategoryDrag {
        Rect initialRect;
        Point2D pointer;
        uint32 edges;
    };

    class CategoryWindow final : public ui::Window {
    public:
        CategoryWindow(
            DesktopEntry category,
            std::span<const DesktopEntry> entries,
            Rect workspace,
            Rect initialRect);

        std::string_view getCategoryId() const { return category.id; }

        void onAttach() override;
        void onResize() override;
        void onGotFocus() override;
        void onLostFocus() override;
        bool onKeyDown(KeyCode key) override;
        bool onMouseDown(
            MouseButton button,
            float x,
            float y) override;
        bool onMouseUp(
            MouseButton button,
            float x,
            float y) override;

    private:
        DesktopEntry category;
        Rect workspace;
        std::vector<DesktopEntry> tools;
        std::shared_ptr<ui::Text> caption;
        std::shared_ptr<ui::Panel> iconGrid;
        std::shared_ptr<ui::VScrollBar> scrollBar;
        std::optional<CategoryDrag> drag;
        std::size_t columns{};
        std::size_t visibleRows{};
        std::size_t firstRow{};

        void requestClose() const;
        void layoutIcons();
        uint32 getResizeEdges(
            float x,
            float y) const;
        void updateDrag(
            float x,
            float y);
    };
}
