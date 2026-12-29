export module etabli.graphics_backend;

import std;
import vireo;

export namespace etabli {
    vireo::Backend parseGraphicsBackend(
        int argc,
        char **argv,
        vireo::Backend defaultBackend) {
        auto backend = defaultBackend;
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
        return backend;
    }

    vireo::ImageFormat getSwapChainFormat(vireo::Backend backend) {
        return backend == vireo::Backend::DIRECTX ? vireo::ImageFormat::R8G8B8A8_SRGB
                                                  : vireo::ImageFormat::B8G8R8A8_SRGB;
    }
}
