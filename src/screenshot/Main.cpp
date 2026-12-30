import std;
import vireo;
import etabli.application_entry;
import etabli.context;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.graphics_backend;
import etabli.json;
import etabli.locale;
import etabli.main_loop;
import etabli.native_window;
import etabli.preferences_store;
import etabli.resources.unique;
import etabli.screenshot.capture;
import etabli.screenshot.window;
import etabli.ui.core;
import etabli.ui.event;
import etabli.utils;
import etabli.window_event;
import etabli.window_handles;

int etabliMain(
    int argc,
    char **argv) try {
    using namespace etabli;
    installInterruptHandler();
    Locale::load("etabli");
    const auto backend = parseGraphicsBackend(argc, argv, vireo::Backend::VULKAN);
    const Context context{{.backendConfiguration = {.backend = backend}}};
    const PreferencesStore preferences{"etabli-screenshot", "window.json"};
    const auto document = preferences.load();
    const auto state = document.getRoot();

    const auto readInt = [&state](const char *name, int fallback, int low, int high) {
        return static_cast<int>(std::clamp<std::int64_t>(state.getInteger(name, fallback), low, high));
    };
    ScreenshotOptions options{static_cast<ScreenshotMode>(readInt("mode", 0, 0, 2)), readInt("delay", 0, 0, 60)};
    NativeWindowConfiguration configuration{
        .title = _T("etabli_screenshot"),
        .size = {readInt("width", 700, 500, 8192), readInt("height", 480, 380, 8192)},
        .swapChainConfiguration = {.format = getSwapChainFormat(backend)},
        .iconPath = getResourceDirectory() / "icons" / "etabli-screenshot.png",
        .appId = "etabli-screenshot"};
    std::filesystem::path image;
    bool failed{};
    while (!isInterrupted()) {
        std::optional<ScreenshotOptions> request;
        bool restart{};
        std::optional<std::string> windows;
        {
            NativeWindow native{configuration};
            configuration.system = native.handles().system;
            native.setUiDefaultFontScale(1.05f);
            const auto panel = std::make_shared<ScreenshotWindow>(options, std::exchange(image, {}), failed);
            native.fitUiWindowToCanvas(panel);
            native.addUiWindow(panel);
            native.activateUiWindow(panel);
            MainLoop loop;
            EventSubscriptions subscriptions;
            subscriptions.subscribe(ScreenshotWindow::CAPTURE, panel->id, [&](const auto &event) {
                request = event.payload;
                if (configuration.system == WindowSystem::wayland && request->mode == ScreenshotMode::WINDOW) {
                    windows = native.getScreenshotWindows();
                }
                loop.requestQuit();
            });
            subscriptions.subscribe(ui::UIEvent::OnClose, panel->id, [&](const auto &) { loop.requestQuit(); });
            subscriptions.subscribe(ScreenshotWindow::RESTART, panel->id, [&](const auto &) {
                restart = true;
                loop.requestQuit();
            });
            subscriptions.subscribe(MainLoop::BEFORE_WINDOW_CLOSE, [&](const auto &) {
                configuration.size = native.getClientSize();
            });
            const auto result = loop.run(native, isInterrupted);
            if (result != 0) {
                return result;
            }
            if (native.isOpen()) {
                configuration.size = native.getClientSize();
            }
            options = panel->getOptions();
            state.set("mode", static_cast<int>(options.mode));
            state.set("delay", options.delay);
            state.set("width", configuration.size.width);
            state.set("height", configuration.size.height);
            try {
                preferences.save(document);
            } catch (const std::exception &error) {
                std::cerr << error.what() << '\n';
            }
        }
        if (restart) {
            failed = false;
            continue;
        }
        if (!request || isInterrupted()) {
            break;
        }
        const auto path = createScreenshotPath();
        auto result = ScreenshotResult::FAILED;
        if (!path.empty()) {
            waitForScreenshot(std::chrono::milliseconds{150}, {});
            try {
                result = captureScreenshot(*request, configuration.system, windows, path, {});
            } catch (const std::exception &error) {
                std::cerr << error.what() << '\n';
            }
        }
        failed = result == ScreenshotResult::FAILED;
        if (result == ScreenshotResult::CAPTURED) {
            image = path;
        } else {
            removeScreenshot(path);
        }
    }
    removeScreenshot(image);
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
