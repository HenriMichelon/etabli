export module etabli.screenshot.capture;

import std;
import etabli.window_handles;

export namespace etabli {
    enum class ScreenshotMode { SCREEN, WINDOW, RECTANGLE };
    enum class ScreenshotResult { CAPTURED, CANCELLED, FAILED };

    struct ScreenshotOptions {
        ScreenshotMode mode{ScreenshotMode::SCREEN};
        int delay{};
    };

    struct ScreenshotRegion {
        int x;
        int y;
        int width;
        int height;
    };

    void openScreenshotFile(const std::filesystem::path &path);
    std::filesystem::path createScreenshotPath();
    void removeScreenshot(const std::filesystem::path &path);
    bool waitForScreenshot(
        std::chrono::milliseconds duration,
        std::stop_token stop);
    bool writeScreenshotPng(
        const std::filesystem::path &path,
        int width,
        int height,
        std::span<const unsigned char> pixels);
    ScreenshotResult captureScreenshot(
        ScreenshotOptions options,
        WindowSystem system,
        const std::optional<ScreenshotRegion> &region,
        const std::filesystem::path &path,
        std::stop_token stop);
    std::filesystem::path chooseScreenshotDestination(const std::filesystem::path &suggested);
}
