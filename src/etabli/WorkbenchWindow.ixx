export module etabli.app.workbench_window;

import std;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.name_filter;
import etabli.ui.icon_grid;
import etabli.ui.icon_svg;
import etabli.ui.menu;
import etabli.ui.ruler_popup;
import etabli.ui.table;
import etabli.window_event;

export namespace etabli {
    class WorkbenchWindow : public ui::FloatingWindow {
    public:
        float getZoom() const { return zoom; }
        bool isListView() const { return listView; }

        float getScrollPosition() const;
        void setScrollPosition(float position);

        bool showsHiddenFiles() const { return showHiddenFiles; }

        bool clearNameFilter() { return nameFilter.clear(); }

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
            float zoom = 1.0f,
            bool showHiddenFiles = false);

        void createViews(bool multiSelection = false);
        static std::string formatFileSize(std::uintmax_t bytes);
        void onGotFocus() override;
        void setListView(bool enabled);
        void setZoom(float factor);
        void setShowHiddenFiles(bool enabled) { showHiddenFiles = enabled; }
        ui::Widget &activeView() const;
        int32 getSelectedIndex() const;
        bool onShortcutKey(const Key &key) override;
        const std::set<int32> &getSelectedIndices() const;
        void setSelectedIndices(std::set<int32> indices);

        bool hasNameFilterFocus() const { return nameFilter.hasFocus(); }
        bool matchesNameFilter(std::string_view name) const { return nameFilter.matches(name); }
        virtual void onNameFilterChanged() = 0;

    private:
        ui::NameFilter nameFilter;

        Rect decorationActionAnchor;
        std::shared_ptr<ui::Button> viewButton;
        std::shared_ptr<ui::Button> zoomButton;
        std::shared_ptr<ui::Button> preferencesButton;
        std::shared_ptr<ui::IconSVG> viewGlyph;
        std::weak_ptr<ui::RulerPopup> zoomPopup;
        std::weak_ptr<ui::PopupMenu> preferencesPopup;
        bool listView{};
        float zoom{1.0f};
        bool showHiddenFiles{};
        std::optional<std::tuple<int32, std::size_t, std::size_t, std::uintmax_t>> decorationSummary;

        bool onTextInput(const std::string &text) override;
        void onUnhandledTextInput(const std::string &text) override;
        static float clampZoom(float factor);
        void applyZoom();
        void openPreferencesPopup();
        void toggleZoomPopup();
        void closeZoomPopup();
        void updateViewButton();
        void updateDecorationSummary();
        void setDecorationSummary(const std::string &summary);
        virtual std::optional<std::uintmax_t> getItemSize(int32) const { return std::nullopt; }
        virtual void toggleView() = 0;
        virtual void onZoomChanged() = 0;
        virtual void onHiddenFilesChanged();
    };
}
