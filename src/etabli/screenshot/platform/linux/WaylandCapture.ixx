export module etabli.screenshot.wayland;

import std;
import etabli.screenshot.capture;

export namespace etabli {
    struct WaylandScreenshotPreview {
        ScreenshotRegion desktop;
        std::optional<std::vector<ScreenshotRegion>> targets;
    };

    std::expected<
        WaylandScreenshotPreview,
        ScreenshotResult>
    captureWaylandPreview(
        ScreenshotMode mode,
        const std::optional<std::string> &windows,
        const std::filesystem::path &path);

    ScreenshotResult captureWayland(
        ScreenshotOptions options,
        const std::optional<ScreenshotRegion> &region,
        const std::filesystem::path &path,
        std::stop_token stop);
}
