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
#include <csetjmp>
#include <cstddef>
#include <cstdio>
#include <jpeglib.h>
#include <png.h>
module etabli.resources.image_decode;

import std;

namespace etabli {
    DecodedImage decodePng(
        std::span<const char> png,
        const std::string &name) {
        png_image decoded{};
        decoded.version = PNG_IMAGE_VERSION;
        const auto cleanup = std::unique_ptr<png_image, decltype(&png_image_free)>{&decoded, png_image_free};
        if (!png_image_begin_read_from_memory(&decoded, png.data(), png.size())) {
            throw std::runtime_error("Cannot read image " + name + ": " + decoded.message);
        }
        decoded.format = PNG_FORMAT_RGBA;
        DecodedImage image{decoded.width, decoded.height, std::vector<std::uint8_t>(PNG_IMAGE_SIZE(decoded))};
        if (!png_image_finish_read(&decoded, nullptr, image.pixels.data(), 0, nullptr)) {
            throw std::runtime_error("Cannot decode image " + name + ": " + decoded.message);
        }
        return image;
    }

    struct JpegError {
        jpeg_error_mgr manager;
        std::jmp_buf recovery;
        char message[JMSG_LENGTH_MAX];
    };

    struct JpegReadState {
        jpeg_decompress_struct decoder{};
        JpegError error{};
        DecodedImage image{};
        std::vector<JSAMPLE> row;
    };

    DecodedImage decodeJpeg(
        std::span<const char> bytes,
        const std::string &name) {
        if (bytes.size() > std::numeric_limits<unsigned long>::max()) {
            throw std::runtime_error("JPEG file is too large: " + name);
        }
        const auto state = std::make_unique<JpegReadState>();
        auto &decoder = state->decoder;
        decoder.err = jpeg_std_error(&state->error.manager);
        decoder.client_data = &state->error;
        decoder.err->error_exit = [](j_common_ptr context) {
            auto &error = *static_cast<JpegError *>(context->client_data);
            context->err->format_message(context, error.message);
            std::longjmp(error.recovery, 1);
        };
        const auto cleanup = std::unique_ptr<jpeg_decompress_struct, decltype(&jpeg_destroy_decompress)>{
            &decoder,
            jpeg_destroy_decompress};
        if (setjmp(state->error.recovery)) {
            throw std::runtime_error("Cannot decode image " + name + ": " + state->error.message);
        }

        jpeg_create_decompress(&decoder);
        jpeg_mem_src(
            &decoder,
            reinterpret_cast<const unsigned char *>(bytes.data()),
            static_cast<unsigned long>(bytes.size()));
        jpeg_read_header(&decoder, TRUE);
        const auto cmyk = decoder.jpeg_color_space == JCS_CMYK || decoder.jpeg_color_space == JCS_YCCK;
        decoder.out_color_space = cmyk ? JCS_CMYK : JCS_RGB;
        jpeg_start_decompress(&decoder);
        auto &image = state->image;
        image.width = decoder.output_width;
        image.height = decoder.output_height;
        constexpr auto rgbaChannels = 4;
        if (image.width == 0 || image.height == 0 ||
            image.pixels.max_size() / rgbaChannels / image.width < image.height) {
            throw std::runtime_error("Invalid JPEG dimensions: " + name);
        }
        image.pixels.resize(static_cast<std::size_t>(image.width) * image.height * rgbaChannels);
        const auto channels = static_cast<std::size_t>(decoder.output_components);
        state->row.resize(static_cast<std::size_t>(image.width) * channels);
        while (decoder.output_scanline < image.height) {
            auto *output = image.pixels.data() +
                           static_cast<std::size_t>(decoder.output_scanline) * image.width * rgbaChannels;
            auto row = state->row.data();
            jpeg_read_scanlines(&decoder, &row, 1);
            for (std::size_t column = 0; column < image.width; ++column) {
                const auto *pixel = row + column * channels;
                for (std::size_t channel = 0; channel < 3; ++channel) {
                    auto value = pixel[channel];
                    if (cmyk) {
                        value = decoder.saw_Adobe_marker ? value * pixel[3] / 255
                                                         : (255 - value) * (255 - pixel[3]) / 255;
                    }
                    output[channel] = value;
                }
                output[3] = 255;
                output += rgbaChannels;
            }
        }
        jpeg_finish_decompress(&decoder);
        return std::move(image);
    }

    DecodedImage decodeImage(
        const std::filesystem::path &path,
        const std::string &name) {
        std::ifstream file{path, std::ios::binary};
        if (!file) {
            throw std::runtime_error("Cannot open image " + name);
        }
        file.exceptions(std::ios::badbit);
        const std::vector<char> bytes{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
        const auto jpeg = bytes.size() >= 2 && static_cast<unsigned char>(bytes[0]) == 0xff &&
                          static_cast<unsigned char>(bytes[1]) == 0xd8;
        return jpeg ? decodeJpeg(bytes, name) : decodePng(bytes, name);
    }
}
