export module etabli.screenshot.wayland;

import std;
import etabli.screenshot.capture;

export namespace etabli {
    ScreenshotResult captureWayland(
        ScreenshotOptions options,
        const std::optional<std::string> &windows,
        const std::filesystem::path &path,
        std::stop_token stop);
}
