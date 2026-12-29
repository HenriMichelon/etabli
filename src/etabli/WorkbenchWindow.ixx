export module etabli.app.workbench_window;

import std;
import etabli.app.theme;
import etabli.types;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.icon_grid;
import etabli.ui.icon_svg;
import etabli.ui.ruler_popup;
import etabli.ui.table;

export namespace etabli {
    class WorkbenchWindow : public ui::FloatingWindow {
    public:
        float getZoom() const { return zoom; }
        bool isListView() const { return listView; }

        void onAttach() override;
        void onDetach() override;

    protected:
        const theme::Theme &appearance;
        std::shared_ptr<ui::IconGrid> iconGrid;
        std::shared_ptr<ui::Table> table;

        WorkbenchWindow(
            ui::FloatingWindowConfiguration configuration,
            const theme::Theme &appearance,
            bool listView = false,
            float zoom = 1.0f);

        void createViews();
        void setListView(bool enabled);
        void setZoom(float factor);
        ui::Widget &activeView() const;
        int32 getSelectedIndex() const;

    private:
        std::shared_ptr<ui::Button> viewButton;
        std::shared_ptr<ui::Button> zoomButton;
        std::shared_ptr<ui::IconSVG> viewGlyph;
        std::weak_ptr<ui::RulerPopup> zoomPopup;
        bool listView{};
        float zoom{1.0f};

        static float clampZoom(float factor);
        void applyZoom();
        void toggleZoomPopup();
        void closeZoomPopup();
        void updateViewButton();
        virtual void toggleView() = 0;
        virtual void onZoomChanged() = 0;
    };
}
