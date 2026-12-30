export module etabli.screenshot.window;

import std;
import etabli.screenshot.capture;
import etabli.event_manager;
import etabli.ui.floating_window;
import etabli.ui.spin_box;
import etabli.resources.image;

export namespace etabli {
    class ScreenshotWindow : public ui::FloatingWindow {
    public:
        inline static constexpr Event<ScreenshotOptions> CAPTURE{};
        inline static constexpr Event<> RESTART{};

        ScreenshotWindow(
            ScreenshotOptions options,
            std::filesystem::path image,
            bool failed);
        ~ScreenshotWindow() override;
        ScreenshotOptions getOptions() const;

    private:
        ScreenshotOptions options;
        std::filesystem::path image;
        std::shared_ptr<const Image> previewImage;
        std::shared_ptr<ui::SpinBox> delayField;
        bool failed;
        bool opened{};

        void onAttach() override;
    };
}
