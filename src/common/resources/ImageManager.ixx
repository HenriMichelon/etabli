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

export module etabli.resources.image_manager;

import std;
import etabli.resources.image_decode;
import vireo;
export import etabli.resources.image;

export namespace etabli {
    class ImageManager {
    public:
        void setDevice(const vireo::Vireo &device);

        const Image &load(const std::string &filename);
        std::shared_ptr<const Image> open(const std::string &filename);

        std::shared_ptr<const Image> create(
            std::span<const char> png,
            const std::string &name,
            vireo::ImageFormat format);

        std::shared_ptr<const Image> create(
            const DecodedImage &image,
            const std::string &name);

    private:
        std::mutex mutex;
        std::shared_ptr<const vireo::Vireo> device;
        std::shared_ptr<vireo::SubmitQueue> uploadQueue;
        std::map<std::filesystem::path, std::shared_ptr<const Image>> images;

        std::shared_ptr<const Image> read(
            const std::filesystem::path &path,
            const std::string &name);
        std::shared_ptr<const Image> upload(
            std::span<const std::uint8_t> pixels,
            std::uint32_t width,
            std::uint32_t height,
            const std::string &name,
            vireo::ImageFormat format);
    };
}
