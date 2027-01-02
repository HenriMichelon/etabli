/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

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
