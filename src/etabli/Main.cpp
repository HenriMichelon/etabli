import std;
import vireo;
import etabli.application_entry;
import etabli.context;
import etabli.geometry_2d;
import etabli.graphics_backend;
import etabli.locale;
import etabli.native_window;
import etabli.utils;
import etabli.app;
import etabli.app.theme;
import etabli.app.theme_preferences;

int etabliMain(
    int argc,
    char **argv) try {
    etabli::installInterruptHandler();

    etabli::Locale::load("etabli");
    const auto backend = etabli::parseGraphicsBackend(argc, argv, vireo::Backend::VULKAN);
    const etabli::ContextConfiguration contextConfiguration{.backendConfiguration = {.backend = backend}};
    auto theme = std::make_unique<etabli::theme::Theme>(etabli::theme::loadPreferredTheme());
    etabli::NativeWindowConfiguration configuration{
        .title = etabli::_T("etabli_title"),
        .mode = etabli::NativeWindowMode::FULLSCREEN,
        .swapChainConfiguration = {.format = etabli::getSwapChainFormat(backend)},
        .iconPath = etabli::getResourceDirectory() / "icons" / "etabli.png",
        .appId = "etabli",
        .stackUiWindows = true,
    };
    etabli::Context context{contextConfiguration};
    while (true) {
        configuration.rendererConfiguration = {};
        if (const auto &color = theme->getDesktopBackground()) {
            configuration.rendererConfiguration.clearColor = {color->r, color->g, color->b, color->a};
        }

        std::unique_ptr<etabli::theme::Theme> nextTheme;
        {
            etabli::Etabli application{configuration, *theme};
            const auto result = application.run(etabli::isInterrupted);
            nextTheme = application.takeNextTheme();
            if (result != 0 || !nextTheme || etabli::isInterrupted()) {
                return result;
            }
        }
        theme = std::move(nextTheme);
    }
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
