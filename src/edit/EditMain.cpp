#include <csignal>
import std;
import vireo;
import etabli.context;
import etabli.edit;
import etabli.edit.events;
import etabli.locale;
import etabli.log;
import etabli.native_window;

namespace {
    std::atomic_flag interrupted;

    void handleInterrupt(int) { interrupted.test_and_set(std::memory_order_relaxed); }
}

int etabliMain(
    int argc,
    char **argv) try {
    if (std::signal(SIGINT, handleInterrupt) == SIG_ERR) {
        throw std::runtime_error("Unable to install the SIGINT handler");
    }

    etabli::Locale::load("common");
    etabli::Locale::load("edit");

    auto backend = vireo::Backend::VULKAN;
    if constexpr (vireo::getPlatform() == vireo::Platform::WINDOWS) {
        backend = vireo::Backend::DIRECTX;
    }

    constexpr std::string_view backendOption{"--backend="};
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument{argv[index]};
        if (!argument.starts_with(backendOption)) {
            continue;
        }

        const auto value = argument.substr(backendOption.size());
        if (value == "VULKAN") {
            backend = vireo::Backend::VULKAN;
        } else if (value == "DIRECTX") {
            backend = vireo::Backend::DIRECTX;
        } else {
            throw std::invalid_argument("Invalid value for --backend. Expected VULKAN or DIRECTX.");
        }
    }

    const auto swapChainFormat = backend == vireo::Backend::DIRECTX ? vireo::ImageFormat::R8G8B8A8_SRGB
                                                                    : vireo::ImageFormat::B8G8R8A8_SRGB;
    const etabli::ContextConfiguration contextConfiguration{.backendConfiguration = {.backend = backend}};

    std::filesystem::path iconPath{ETABLI_EDIT_ICON_DIR "/edit.png"};
#ifdef __linux__
    std::error_code iconError;
    if (!std::filesystem::exists(iconPath, iconError)) {
        iconPath = ETABLI_EDIT_INSTALLED_ICON;
    }
#endif

    const etabli::NativeWindowConfiguration windowConfiguration{
        .title = "Etabli Edit",
        .size = {800, 600},
        .mode = etabli::NativeWindowMode::MAXIMIZED,
        .rendererConfiguration = {.clearColor = {0.032f, 0.036f, 0.045f, 1.0f}},
        .swapChainConfiguration =
            {.format = swapChainFormat, .presentMode = vireo::PresentMode::VSYNC, .framesInFlight = 1},
        .iconPath = std::move(iconPath),
        .appId = "etabli-edit"};

    etabli::Context context{contextConfiguration};

    etabli::Log::init({.loggingMode = etabli::LOGGING_MODE_STDOUT | etabli::LOGGING_MODE_CALLBACK});

    const auto shutdownLog = [](etabli::Context *activeContext) {
        activeContext->asyncTasks._waitAll();
        etabli::Log::setLogCallback({});
        etabli::Log::shutdown();
    };
    const std::unique_ptr<etabli::Context, decltype(shutdownLog)> logLifetime{&context, shutdownLog};
    etabli::Log::setLogCallback([&events = context.events](const etabli::LogLevel level, const std::string &line) {
        constexpr auto prefixLength = std::string_view{"00:00:00 INFO  "}.size();
        if (level == etabli::LogLevel::INTERNAL || line.size() <= prefixLength) {
            return;
        }
        const auto message = std::string_view{line}.substr(prefixLength);
        events.push(etabli::edit::LOG_MESSAGE, {level, std::string{message}, line});
    });

    etabli::edit::Edit edit{windowConfiguration};
    return edit.run([] { return interrupted.test(std::memory_order_relaxed); });
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
