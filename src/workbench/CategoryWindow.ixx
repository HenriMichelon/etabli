export module etabli.workbench.category_window;

import std;
import etabli.geometry_2d;
import etabli.ui.floating_window;
import etabli.ui.scroll_bar;
import etabli.window_event;
import etabli.workbench.theme;
import etabli.workbench.tool_catalog;

export namespace etabli::workbench {
    class CategoryWindow final : public ui::FloatingWindow {
    public:
        CategoryWindow(
            DesktopEntry category,
            std::span<const DesktopEntry> entries,
            Rect workspace,
            Rect initialRect,
            const theme::Theme &appearance);

        std::string_view getCategoryId() const { return category.id; }

        void onAttach() override;
        void onDetach() override;
        void onResize() override;
        bool onMouseDown(
            MouseButton button,
            float x,
            float y) override;
        bool onMouseUp(
            MouseButton button,
            float x,
            float y) override;

    private:
        const theme::Theme &appearance;
        DesktopEntry category;
        std::string iconResource;
        std::vector<DesktopEntry> tools;
        std::shared_ptr<ui::VScrollBar> scrollBar;
        std::size_t columns{};
        std::size_t visibleRows{};
        std::size_t firstRow{};

        void layoutIcons();
    };
}
