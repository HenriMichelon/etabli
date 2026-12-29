import std;
import vireo;
import etabli.application_entry;
import etabli.context;
import etabli.graphics_backend;
import etabli.locale;
import etabli.native_window;
import etabli.workbench;
import etabli.workbench.theme;

int etabliMain(
    int argc,
    char **argv) try {
    etabli::installInterruptHandler();

    etabli::Locale::load("workbench");
    const auto backend = etabli::parseGraphicsBackend(argc, argv, vireo::Backend::VULKAN);
    const etabli::ContextConfiguration contextConfiguration{.backendConfiguration = {.backend = backend}};
    const etabli::NativeWindowConfiguration configuration{
        .title = etabli::_T("workbench_title"),
        .mode = etabli::NativeWindowMode::FULLSCREEN,
        .rendererConfiguration = {.clearColor = etabli::workbench::theme::DESKTOP_COLOR},
        .swapChainConfiguration = {.format = etabli::getSwapChainFormat(backend)},
        .appId = "etabli-workbench",
        .stackUiWindows = true,
    };
    etabli::Context context{contextConfiguration};
    etabli::workbench::Workbench workbench{configuration};
    return workbench.run(etabli::isInterrupted);
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
