import std;
import vireo;
import etabli.context;
import etabli.edit;
import etabli.locale;
import etabli.native_window;

int etabliMain() try {
    etabli::Locale::load("common");
    etabli::Locale::load("edit");

    const etabli::ContextConfiguration contextConfiguration{
        .backendConfiguration = {.backend = vireo::Backend::VULKAN}};
    const etabli::NativeWindowConfiguration windowConfiguration{
        .title = "Etabli Edit",
        .size = {800, 600},
        .mode = etabli::NativeWindowMode::MAXIMIZED,
        .rendererConfiguration = {.clearColor = {0.032f, 0.036f, 0.045f, 1.0f}},
        .swapChainConfiguration = {
            .format = vireo::ImageFormat::B8G8R8A8_SRGB,
            .presentMode = vireo::PresentMode::VSYNC,
            .framesInFlight = 1}};
    etabli::Context context{contextConfiguration};
    etabli::edit::Edit edit{windowConfiguration};
    return edit.run();
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
