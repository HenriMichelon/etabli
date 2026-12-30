export module etabli.screenshot.selection_window;

import std;
import etabli.app.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.resources.image;
import etabli.screenshot.capture;
import etabli.ui.floating_window;
import etabli.ui.image_selection;
import etabli.window_event;

export namespace etabli {
    class ScreenshotSelectionWindow : public ui::FloatingWindow {
    public:
        inline static constexpr Event<ScreenshotRegion> SELECTED{};

        ScreenshotSelectionWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance,
            const std::filesystem::path &path,
            ScreenshotRegion desktop,
            std::optional<std::vector<ScreenshotRegion>> targets);

    private:
        std::shared_ptr<const Image> image;
        std::shared_ptr<ui::ImageSelection> picker;
        ScreenshotRegion desktop;
        std::optional<std::vector<Rect>> targets;

        void onAttach() override;
        bool onMouseUp(
            MouseButton button,
            float x,
            float y) override;
    };
}
