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
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <png.h>
#include <shlobj.h>
#include <shobjidl.h>

export module etabli.platform.win32.shell_icon;

import std;

export namespace etabli {
    std::vector<char> getShellIcon(IShellItemImageFactory &factory) {
        HBITMAP rawBitmap{};
        if (FAILED(factory.GetImage({48, 48}, SIIGBF_ICONONLY, &rawBitmap))) {
            return {};
        }
        const auto deleteBitmap = [](HBITMAP bitmap) { DeleteObject(bitmap); };
        const std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(deleteBitmap)> bitmap{
            rawBitmap,
            deleteBitmap};
        BITMAP details{};
        if (!GetObjectW(bitmap.get(), sizeof(details), &details) || details.bmWidth <= 0 || details.bmHeight <= 0) {
            return {};
        }
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = details.bmWidth;
        info.bmiHeader.biHeight = -details.bmHeight;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        const auto deleteContext = [](HDC context) { DeleteDC(context); };
        const std::unique_ptr<std::remove_pointer_t<HDC>, decltype(deleteContext)> context{
            CreateCompatibleDC(nullptr),
            deleteContext};
        const auto height = static_cast<UINT>(details.bmHeight);
        std::vector<unsigned char> pixels(static_cast<std::size_t>(details.bmWidth) * height * 4);
        if (!context || GetDIBits(context.get(), bitmap.get(), 0, height, pixels.data(), &info, DIB_RGB_COLORS) !=
                            static_cast<int>(height)) {
            return {};
        }

        bool hasAlpha{};
        for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
            const auto alpha = static_cast<unsigned>(pixels[pixel + 3]);
            if (alpha == 0) {
                continue;
            }
            hasAlpha = true;
            for (std::size_t component = 0; component < 3; ++component) {
                auto &channel = pixels[pixel + component];
                channel = static_cast<unsigned char>(std::min(255u, (channel * 255u + alpha / 2) / alpha));
            }
        }
        if (!hasAlpha) {
            return {};
        }

        png_image image{};
        image.version = PNG_IMAGE_VERSION;
        image.width = static_cast<png_uint_32>(details.bmWidth);
        image.height = height;
        image.format = PNG_FORMAT_BGRA;
        png_alloc_size_t size{};
        if (!png_image_write_to_memory(&image, nullptr, &size, 0, pixels.data(), 0, nullptr)) {
            return {};
        }
        std::vector<char> encoded(size);
        if (!png_image_write_to_memory(&image, encoded.data(), &size, 0, pixels.data(), 0, nullptr)) {
            return {};
        }
        encoded.resize(size);
        return encoded;
    }

    std::vector<char> getShellIcon(const std::wstring &path) {
        if (path.empty()) {
            return {};
        }
        IShellItemImageFactory *rawFactory{};
        if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&rawFactory)))) {
            return {};
        }
        const auto release = [](IShellItemImageFactory *factory) { factory->Release(); };
        const std::unique_ptr<IShellItemImageFactory, decltype(release)> factory{rawFactory, release};
        return getShellIcon(*factory);
    }
}
