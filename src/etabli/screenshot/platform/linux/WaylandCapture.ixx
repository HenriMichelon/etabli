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

export module etabli.screenshot.wayland;

import std;
import etabli.screenshot.capture;

export namespace etabli {
    struct WaylandScreenshotPreview {
        ScreenshotRegion desktop;
        std::optional<std::vector<ScreenshotRegion>> targets;
    };

    std::expected<
        WaylandScreenshotPreview,
        ScreenshotResult>
    captureWaylandPreview(
        ScreenshotMode mode,
        const std::optional<std::string> &windows,
        const std::filesystem::path &path);

    ScreenshotResult captureWayland(
        ScreenshotOptions options,
        const std::optional<ScreenshotRegion> &region,
        const std::filesystem::path &path,
        std::stop_token stop);
}
