import std;
import vireo;
import etabli.application_entry;
import etabli.context;
import etabli.geometry_2d;
import etabli.graphics_backend;
import etabli.locale;
import etabli.native_window;
import etabli.utils;
import etabli.workbench;
import etabli.workbench.theme;

int etabliMain(
    int argc,
    char **argv) try {
    etabli::installInterruptHandler();

    etabli::Locale::load("workbench");
    const auto backend = etabli::parseGraphicsBackend(argc, argv, vireo::Backend::VULKAN);
    const etabli::ContextConfiguration contextConfiguration{.backendConfiguration = {.backend = backend}};
    const auto themeDirectory = etabli::getResourceDirectory() / "workbench" / "themes";
    const etabli::workbench::theme::Theme theme{themeDirectory / "default.json", themeDirectory / "workbench.json"};
    etabli::UiRendererConfiguration rendererConfiguration;
    if (const auto &color = theme.getDesktopBackground()) {
        rendererConfiguration.clearColor = {color->r, color->g, color->b, color->a};
    }
    const etabli::NativeWindowConfiguration configuration{
        .title = etabli::_T("workbench_title"),
        .mode = etabli::NativeWindowMode::FULLSCREEN,
        .rendererConfiguration = rendererConfiguration,
        .swapChainConfiguration = {.format = etabli::getSwapChainFormat(backend)},
        .appId = "etabli-workbench",
        .stackUiWindows = true,
    };
    etabli::Context context{contextConfiguration};
    etabli::workbench::Workbench workbench{configuration, theme};
    return workbench.run(etabli::isInterrupted);
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
