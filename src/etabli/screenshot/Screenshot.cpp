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

module;
#include <png.h>

module etabli.screenshot.capture;

import std;

namespace etabli {
    std::filesystem::path createScreenshotPath() {
        std::error_code error;
        const auto temporary = std::filesystem::temp_directory_path(error);
        if (error) {
            return {};
        }
        std::random_device random;
        for (int attempt = 0; attempt < 8; ++attempt) {
            const auto directory = temporary / std::format("etabli-screenshot-{:08x}{:08x}", random(), random());
            if (std::filesystem::create_directory(directory, error)) {
#ifndef _WIN32
                std::filesystem::permissions(directory, std::filesystem::perms::owner_all, error);
                if (error) {
                    std::error_code cleanup;
                    std::filesystem::remove(directory, cleanup);
                    return {};
                }
#endif
                return directory / "Screenshot.png";
            }
            if (error) {
                return {};
            }
        }
        return {};
    }

    void removeScreenshot(const std::filesystem::path &path) {
        if (!path.empty()) {
            std::error_code error;
            std::filesystem::remove(path, error);
            std::filesystem::remove(path.parent_path(), error);
        }
    }

    bool waitForScreenshot(
        std::chrono::milliseconds duration,
        std::stop_token stop) {
        std::condition_variable_any wait;
        std::mutex mutex;
        std::unique_lock lock{mutex};
        wait.wait_for(lock, stop, duration, [] { return false; });
        return !stop.stop_requested();
    }

    bool writeScreenshotPng(
        const std::filesystem::path &path,
        int width,
        int height,
        std::span<const unsigned char> pixels) {
        png_image image{};
        image.version = PNG_IMAGE_VERSION;
        image.width = width;
        image.height = height;
        image.format = PNG_FORMAT_BGRA;
        png_alloc_size_t size{};
        if (!png_image_write_to_memory(&image, nullptr, &size, 0, pixels.data(), 0, nullptr)) {
            return false;
        }
        std::vector<char> encoded(size);
        if (!png_image_write_to_memory(&image, encoded.data(), &size, 0, pixels.data(), 0, nullptr)) {
            return false;
        }
        std::ofstream file{path, std::ios::binary};
        file.write(encoded.data(), static_cast<std::streamsize>(size));
        file.close();
        return static_cast<bool>(file);
    }
}
