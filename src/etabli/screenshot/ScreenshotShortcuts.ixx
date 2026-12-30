export module etabli.app.screenshot_shortcuts;

import std;
import etabli.ui.key_chord;
import etabli.window_handles;

export namespace etabli {
    class ScreenshotShortcuts {
    public:
        ScreenshotShortcuts(WindowSystem system);
        ~ScreenshotShortcuts();

        bool poll(
            const std::array<
                std::optional<KeyChord>,
                2> &bindings);

    private:
        struct Backend;
        std::unique_ptr<Backend> backend;
    };

}
