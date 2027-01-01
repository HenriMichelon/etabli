import std;
import vireo;
import etabli.application_entry;
import etabli.context;
import etabli.geometry_2d;
import etabli.graphics_backend;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.utils;
import etabli.window_backend;
import etabli.window_handles;
import etabli.app;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.app.theme_preferences;

int etabliMain(
    int argc,
    char **argv) try {
    etabli::installInterruptHandler();

    auto sessionMode = etabli::SessionMode::APPLICATION;
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};
        if (argument == "--session") {
            sessionMode = etabli::SessionMode::NESTED;
        } else if (argument == "--desktop-session") {
            sessionMode = etabli::SessionMode::LOGIN;
        }
    }
    const auto session = sessionMode != etabli::SessionMode::APPLICATION;

    etabli::Locale::load("etabli");
    const auto backend = etabli::parseGraphicsBackend(argc, argv, vireo::Backend::VULKAN);
    const etabli::ContextConfiguration contextConfiguration{
        .backendConfiguration = {.backend = backend},
        .loggingConfiguration = {.loggingMode = etabli::LOGGING_MODE_STDOUT | etabli::LOGGING_MODE_FILE},
    };
    auto theme = std::make_unique<etabli::theme::Theme>(etabli::theme::loadPreferredTheme());
    etabli::NativeWindowConfiguration configuration{
        .mode = session ? etabli::NativeWindowMode::NORMAL : etabli::NativeWindowMode::FULLSCREEN,
        .system = session ? etabli::WindowSystem::wayland : etabli::WindowSystem::automatic,
        .swapChainConfiguration = {.format = etabli::getSwapChainFormat(backend)},
        .iconPath = etabli::getResourceDirectory() / "icons" / "etabli.png",
        .appId = "etabli",
        .stackUiWindows = true,
        .role = session ? etabli::NativeWindowRole::DESKTOP : etabli::NativeWindowRole::TOPLEVEL,
        .paceWaylandFrames = session,
    };
    etabli::Context context{contextConfiguration};
    while (true) {
        configuration.title = etabli::_T("etabli_title");
        configuration.rendererConfiguration = {};
        if (const auto &color = theme->getDesktopBackground()) {
            configuration.rendererConfiguration.clearColor = {color->r, color->g, color->b, color->a};
        }

        std::unique_ptr<etabli::theme::Theme> nextTheme;
        {
            etabli::Etabli application{configuration, *theme, sessionMode};
            const auto result = application.run(etabli::isInterrupted);
            nextTheme = application.takeNextTheme();
            if (result != 0 || (!nextTheme && !application.hasLanguageChanged()) || etabli::isInterrupted()) {
                return result;
            }
        }
        if (nextTheme) {
            theme = std::move(nextTheme);
        }
    }
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
