export module etabli.resources.thumbnail_image;

import std;
import etabli.resources.image_decode;

export namespace etabli {
    constexpr std::uint32_t thumbnailExtent = 128;

    bool supportsThumbnail(const std::filesystem::path &path);
    DecodedImage createThumbnail(const std::filesystem::path &path);
}
