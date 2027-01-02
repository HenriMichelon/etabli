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

module etabli.resources.thumbnail_image;

import std;
import etabli.geometry_2d;
import etabli.resources.image_decode;
import etabli.resources.svg;

namespace etabli {
    namespace {
        std::u8string extension(const std::filesystem::path &path) {
            auto value = path.extension().u8string();
            std::ranges::transform(value, value.begin(), [](char8_t ch) {
                return ch >= u8'A' && ch <= u8'Z' ? static_cast<char8_t>(ch + (u8'a' - u8'A')) : ch;
            });
            return value;
        }

        DecodedImage makeThumbnail(
            double ratio,
            std::uint32_t extent) {
            const auto width = static_cast<std::uint32_t>(
                std::clamp(std::round(extent * std::min(ratio, 1.0)), 1.0, double(extent)));
            const auto height = static_cast<std::uint32_t>(
                std::clamp(std::round(extent / std::max(ratio, 1.0)), 1.0, double(extent)));
            return {width, height, std::vector<std::uint8_t>(width * height * 4)};
        }

        DecodedImage renderSVG(const SVG &svg) {
            if (svg.getPaints().empty() || !std::isfinite(svg.getAspectRatio()) || svg.getAspectRatio() <= 0) {
                return {};
            }
            auto image = makeThumbnail(svg.getAspectRatio(), thumbnailExtent);
            constexpr int samples = 2;
            for (std::uint32_t y = 0; y < image.height; ++y) {
                for (std::uint32_t x = 0; x < image.width; ++x) {
                    std::array<float, 4> sum{};
                    for (int sy = 0; sy < samples; ++sy) {
                        for (int sx = 0; sx < samples; ++sx) {
                            const auto px = (x + (sx + 0.5f) / samples) / image.width;
                            const auto py = (y + (sy + 0.5f) / samples) / image.height;
                            std::array<float, 4> pixel{};
                            for (const auto &paint : svg.getPaints()) {
                                if (containsSVGPoint(*paint.shape, px, py)) {
                                    const auto [r, g, b, a] = paint.color;
                                    pixel = {
                                        r * a + pixel[0] * (1 - a),
                                        g * a + pixel[1] * (1 - a),
                                        b * a + pixel[2] * (1 - a),
                                        a + pixel[3] * (1 - a)};
                                }
                            }
                            for (std::size_t channel = 0; channel < sum.size(); ++channel) {
                                sum[channel] += pixel[channel];
                            }
                        }
                    }
                    const auto offset = (y * image.width + x) * 4;
                    if (sum[3] > 0) {
                        for (std::size_t channel = 0; channel < 3; ++channel) {
                            image.pixels[offset + channel] = std::lround(
                                255 * std::clamp(sum[channel] / sum[3], 0.0f, 1.0f));
                        }
                        image.pixels[offset + 3] = std::lround(
                            255 * std::clamp(sum[3] / (samples * samples), 0.0f, 1.0f));
                    }
                }
            }
            return image;
        }
    }

    bool supportsThumbnail(const std::filesystem::path &path) {
        const auto suffix = extension(path);
        return suffix == u8".png" || suffix == u8".jpg" || suffix == u8".jpeg" || suffix == u8".svg";
    }

    DecodedImage createThumbnail(const std::filesystem::path &path) {
        const auto utf8 = path.generic_u8string();
        const std::string name{utf8.begin(), utf8.end()};
        if (extension(path) == u8".svg") {
            return renderSVG(SVG::load(name));
        }
        auto source = decodeImage(path, name);
        const auto extent = std::min(thumbnailExtent, std::max(source.width, source.height));
        auto image = makeThumbnail(double(source.width) / source.height, extent);
        for (std::uint32_t y = 0; y < image.height; ++y) {
            const auto top = std::uint64_t(y) * source.height / image.height;
            const auto bottom = std::uint64_t(y + 1) * source.height / image.height;
            for (std::uint32_t x = 0; x < image.width; ++x) {
                const auto left = std::uint64_t(x) * source.width / image.width;
                const auto right = std::uint64_t(x + 1) * source.width / image.width;
                std::array<std::uint64_t, 4> sum{};
                for (auto sy = top; sy < bottom; ++sy) {
                    for (auto sx = left; sx < right; ++sx) {
                        const auto *pixel = source.pixels.data() + (sy * source.width + sx) * 4;
                        for (std::size_t channel = 0; channel < 3; ++channel) {
                            sum[channel] += pixel[channel] * pixel[3];
                        }
                        sum[3] += pixel[3];
                    }
                }
                const auto offset = (y * image.width + x) * 4;
                if (sum[3] > 0) {
                    for (std::size_t channel = 0; channel < 3; ++channel) {
                        image.pixels[offset + channel] = (sum[channel] + sum[3] / 2) / sum[3];
                    }
                    const auto area = (bottom - top) * (right - left);
                    image.pixels[offset + 3] = (sum[3] + area / 2) / area;
                }
            }
        }
        return image;
    }
}
