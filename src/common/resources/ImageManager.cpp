module;
#include <png.h>
module etabli.resources.image_manager;

import std;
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
        std::ifstream file{path, std::ios::binary};
        if (!file) {
            throw std::runtime_error("Cannot open image " + filename);
        }
        file.exceptions(std::ios::badbit);
        const std::vector<char> png{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
        auto image = upload(png, filename, vireo::ImageFormat::R8G8B8A8_SRGB);
        return *images.emplace(path, std::move(image)).first->second;
    }

    std::shared_ptr<const Image> ImageManager::create(
        std::span<const char> png,
        const std::string &name,
        vireo::ImageFormat format) {
        auto lock = std::lock_guard(mutex);
        return upload(png, name, format);
    }

    std::shared_ptr<const Image> ImageManager::upload(
        std::span<const char> png,
        const std::string &name,
        vireo::ImageFormat format) {
        if (!device) {
            throw std::logic_error("Set the application's Vireo device before loading images");
        }

        png_image decoded{};
        decoded.version = PNG_IMAGE_VERSION;
        const auto cleanup = std::unique_ptr<png_image, decltype(&png_image_free)>{&decoded, png_image_free};
        if (!png_image_begin_read_from_memory(&decoded, png.data(), png.size())) {
            throw std::runtime_error("Cannot read image " + name + ": " + decoded.message);
        }
        decoded.format = PNG_FORMAT_RGBA;
        std::vector<std::uint8_t> pixels(PNG_IMAGE_SIZE(decoded));
        if (!png_image_finish_read(&decoded, nullptr, pixels.data(), 0, nullptr)) {
            throw std::runtime_error("Cannot decode image " + name + ": " + decoded.message);
        }

        auto texture = device->createImage(format, decoded.width, decoded.height, 1, 1, name);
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
