module;
#include <csetjmp>
#include <cstddef>
#include <cstdio>
#include <jpeglib.h>
#include <png.h>
module etabli.resources.image_manager;

import std;
import etabli.resources.image;
import vireo;

namespace etabli {
    namespace {
        struct DecodedImage {
            std::uint32_t width;
            std::uint32_t height;
            std::vector<std::uint8_t> pixels;
        };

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
    }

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
        std::ifstream file{path, std::ios::binary};
        if (!file) {
            throw std::runtime_error("Cannot open image " + name);
        }
        file.exceptions(std::ios::badbit);
        const std::vector<char> bytes{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
        const auto format = vireo::ImageFormat::R8G8B8A8_SRGB;
        const auto jpeg = bytes.size() >= 2 && static_cast<unsigned char>(bytes[0]) == 0xff &&
                          static_cast<unsigned char>(bytes[1]) == 0xd8;
        const auto decoded = jpeg ? decodeJpeg(bytes, name) : decodePng(bytes, name);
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
