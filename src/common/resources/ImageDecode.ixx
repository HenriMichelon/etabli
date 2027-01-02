export module etabli.resources.image_decode;

import std;

export namespace etabli {
    struct DecodedImage {
        std::uint32_t width;
        std::uint32_t height;
        std::vector<std::uint8_t> pixels;
    };

    DecodedImage decodePng(
        std::span<const char> bytes,
        const std::string &name);
    DecodedImage decodeImage(
        const std::filesystem::path &path,
        const std::string &name);
}
