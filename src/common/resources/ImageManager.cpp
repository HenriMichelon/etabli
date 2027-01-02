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

module etabli.resources.image_manager;

import std;
import etabli.resources.image;
import etabli.resources.image_decode;
import vireo;

namespace etabli {
    void ImageManager::setDevice(const vireo::Vireo &newDevice) {
        auto lock = std::lock_guard(mutex);
        if (device) {
            if (device.get() != &newDevice) {
                throw std::logic_error("Etabli windows must share the application's Vireo device");
            }
            return;
        }
        auto owner = newDevice.shared_from_this();
        auto queue = newDevice.createSubmitQueue(vireo::CommandType::GRAPHIC, "Image uploads");
        device = std::move(owner);
        uploadQueue = std::move(queue);
    }

    const Image &ImageManager::load(const std::string &filename) {
        const auto path = std::filesystem::absolute(std::filesystem::u8path(filename)).lexically_normal();
        auto lock = std::lock_guard(mutex);
        if (const auto cached = images.find(path); cached != images.end()) {
            return *cached->second;
        }
        return *images.emplace(path, read(path, filename)).first->second;
    }

    std::shared_ptr<const Image> ImageManager::open(const std::string &filename) {
        auto lock = std::lock_guard(mutex);
        return read(std::filesystem::u8path(filename), filename);
    }

    std::shared_ptr<const Image> ImageManager::read(
        const std::filesystem::path &path,
        const std::string &name) {
        const auto decoded = decodeImage(path, name);
        const auto format = vireo::ImageFormat::R8G8B8A8_SRGB;
        return upload(decoded.pixels, decoded.width, decoded.height, name, format);
    }

    std::shared_ptr<const Image> ImageManager::create(
        std::span<const char> png,
        const std::string &name,
        vireo::ImageFormat format) {
        auto lock = std::lock_guard(mutex);
        const auto decoded = decodePng(png, name);
        return upload(decoded.pixels, decoded.width, decoded.height, name, format);
    }

    std::shared_ptr<const Image> ImageManager::create(
        const DecodedImage &image,
        const std::string &name) {
        const auto lock = std::lock_guard(mutex);
        return upload(image.pixels, image.width, image.height, name, vireo::ImageFormat::R8G8B8A8_SRGB);
    }

    std::shared_ptr<const Image> ImageManager::upload(
        std::span<const std::uint8_t> pixels,
        std::uint32_t width,
        std::uint32_t height,
        const std::string &name,
        vireo::ImageFormat format) {
        if (!device) {
            throw std::logic_error("Set the application's Vireo device before loading images");
        }
        auto texture = device->createImage(format, width, height, 1, 1, name);
        const auto allocator = device->createCommandAllocator(vireo::CommandType::GRAPHIC);
        const auto commands = allocator->createCommandList();
        commands->begin();
        commands->barrier(texture, vireo::ResourceState::UNDEFINED, vireo::ResourceState::COPY_DST);
        commands->upload(texture, pixels.data());
        commands->barrier(texture, vireo::ResourceState::COPY_DST, vireo::ResourceState::SHADER_READ);
        commands->end();
        uploadQueue->submit({commands});
        uploadQueue->waitIdle();
        return std::make_shared<Image>(std::move(texture));
    }
}
