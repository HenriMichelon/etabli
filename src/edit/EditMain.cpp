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

import std;
import vireo;
import etabli.application_entry;
import etabli.context;
import etabli.edit;
import etabli.edit.events;
import etabli.edit.ui.theme;
import etabli.graphics_backend;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.utils;

int etabliMain(
    int argc,
    char **argv) try {
    etabli::installInterruptHandler();

    etabli::Locale::load("common");
    etabli::Locale::load("edit");

    constexpr auto defaultBackend = vireo::getPlatform() == vireo::Platform::WINDOWS ? vireo::Backend::DIRECTX
                                                                                     : vireo::Backend::VULKAN;
    const auto backend = etabli::parseGraphicsBackend(argc, argv, defaultBackend);
    const etabli::ContextConfiguration contextConfiguration{
        .backendConfiguration = {.backend = backend},
        .loggingConfiguration = {.loggingMode = etabli::LOGGING_MODE_STDOUT | etabli::LOGGING_MODE_CALLBACK}};

    auto iconPath = etabli::edit::Theme::iconPath("edit.png");

    const etabli::NativeWindowConfiguration windowConfiguration{
        .title = "Etabli Edit",
        .size = {800, 600},
        .mode = etabli::NativeWindowMode::MAXIMIZED,
        .rendererConfiguration = {.clearColor = {0.032f, 0.036f, 0.045f, 1.0f}},
        .swapChainConfiguration =
            {.format = etabli::getSwapChainFormat(backend),
             .presentMode = vireo::PresentMode::VSYNC,
             .framesInFlight = 1},
        .iconPath = std::move(iconPath),
        .appId = "etabli-edit"};

    etabli::Context context{contextConfiguration};

    const auto clearLogCallback = [](etabli::Context *activeContext) {
        activeContext->asyncTasks._waitAll();
        etabli::Log::setLogCallback({});
    };
    const std::unique_ptr<etabli::Context, decltype(clearLogCallback)> callbackLifetime{&context, clearLogCallback};
    etabli::Log::setLogCallback([&events = context.events](const etabli::LogLevel level, const std::string &line) {
        constexpr auto prefixLength = std::string_view{"00:00:00 INFO  "}.size();
        if (level == etabli::LogLevel::INTERNAL || line.size() <= prefixLength) {
            return;
        }
        const auto message = std::string_view{line}.substr(prefixLength);
        events.push(etabli::edit::LOG_MESSAGE, {level, std::string{message}, line});
    });

    etabli::edit::Edit edit{windowConfiguration};
    return edit.run(etabli::isInterrupted);
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
