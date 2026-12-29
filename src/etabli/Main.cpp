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

int etabliMain(
    int argc,
    char **argv) try {
    etabli::installInterruptHandler();

    etabli::Locale::load("etabli");
    const auto backend = etabli::parseGraphicsBackend(argc, argv, vireo::Backend::VULKAN);
    const etabli::ContextConfiguration contextConfiguration{.backendConfiguration = {.backend = backend}};
    std::string_view themeId{"etabli3d"};
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};
        constexpr std::string_view option{"--theme="};
        if (argument.starts_with(option)) {
            themeId = argument.substr(option.size());
        }
    }
    const etabli::theme::Theme theme{themeId};
    etabli::UiRendererConfiguration rendererConfiguration;
    if (const auto &color = theme.getDesktopBackground()) {
        rendererConfiguration.clearColor = {color->r, color->g, color->b, color->a};
    }
    const etabli::NativeWindowConfiguration configuration{
        .title = etabli::_T("etabli_title"),
        .mode = etabli::NativeWindowMode::FULLSCREEN,
        .rendererConfiguration = rendererConfiguration,
        .swapChainConfiguration = {.format = etabli::getSwapChainFormat(backend)},
        .iconPath = etabli::getResourceDirectory() / "icons" / "etabli.png",
        .appId = "etabli",
        .stackUiWindows = true,
    };
    etabli::Context context{contextConfiguration};
    etabli::Etabli etabli{configuration, theme};
    return etabli.run(etabli::isInterrupted);
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
