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

export module etabli.resources.cursor_images;

import std;
import etabli.geometry_2d;
import etabli.resources.svg;
import etabli.utils;
import etabli.window_event;

export namespace etabli {
    struct CursorImage {
        int size;
        int hotX;
        int hotY;
        std::vector<std::uint32_t> pixels;
    };

    constexpr int DEFAULT_CURSOR_SIZE = 32;
    constexpr int MAX_CURSOR_SIZE = 256;

    int getLinuxCursorSize() {
        if (const auto *value = std::getenv("XCURSOR_SIZE")) {
            int size{};
            const auto *end = value + std::char_traits<char>::length(value);
            const auto result = std::from_chars(value, end, size);
            if (result.ec == std::errc{} && result.ptr == end && size > 0) {
                return std::min(size, MAX_CURSOR_SIZE);
            }
        }
        return DEFAULT_CURSOR_SIZE;
    }
}

namespace etabli {
    bool isCursorSetId(std::string_view id) {
        return !id.empty() && std::ranges::all_of(id, [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        });
    }

    std::filesystem::path getCursorSetDirectory() { return getResourceDirectory() / "icons" / "cursors"; }

    struct CursorDesign {
        const char *file;
        int hotX;
        int hotY;
    };

    CursorDesign getCursorDesign(MouseCursor cursor) {
        switch (cursor) {
        case MouseCursor::resizeHorizontal:
            return {"resize-horizontal.svg", 16, 16};
        case MouseCursor::resizeVertical:
            return {"resize-vertical.svg", 16, 16};
        case MouseCursor::resizeDiagonalNWSE:
            return {"resize-diagonal.svg", 16, 16};
        case MouseCursor::hand:
            return {"hand.svg", 11, 2};
        case MouseCursor::dragMove:
            return {"drag-move.svg", 2, 2};
        case MouseCursor::dragShortcut:
            return {"drag-shortcut.svg", 2, 2};
        case MouseCursor::dragCopy:
            return {"drag-copy.svg", 2, 2};
        case MouseCursor::dragForbidden:
            return {"drag-forbidden.svg", 2, 2};
        case MouseCursor::text:
            return {"text.svg", 16, 16};
        case MouseCursor::wait:
            return {"wait.svg", 16, 16};
        case MouseCursor::arrow:
            return {"arrow.svg", 2, 2};
        }
        return {"arrow.svg", 2, 2};
    }

}

export namespace etabli {
    bool isCursorSetAvailable(std::string_view id) {
        std::error_code error;
        return isCursorSetId(id) && std::filesystem::is_regular_file(getCursorSetDirectory() / id / "arrow.svg", error);
    }

    std::vector<std::string> getAvailableCursorSets() {
        std::vector<std::string> sets;
        std::error_code error;
        for (std::filesystem::directory_iterator entry{getCursorSetDirectory(), error}, end; entry != end && !error;
             entry.increment(error)) {
            const auto id = entry->path().filename().string();
            if (isCursorSetAvailable(id)) {
                sets.push_back(id);
            }
        }
        std::ranges::sort(sets);
        return sets;
    }

    std::shared_ptr<const CursorImage> getCursorImage(
        const std::string &cursorSet,
        MouseCursor cursor,
        int size) {
        size = std::clamp(size, 1, MAX_CURSOR_SIZE);
        static std::mutex mutex;
        constexpr std::string_view fallback = "etabli3d";
        const std::string_view name = isCursorSetId(cursorSet) ? std::string_view{cursorSet} : fallback;
        static std::map<std::tuple<std::string, MouseCursor, int>, std::shared_ptr<const CursorImage>> images;
        const std::scoped_lock lock{mutex};
        auto [entry, inserted] = images.try_emplace({std::string{name}, cursor, size});
        if (!inserted) {
            return entry->second;
        }

        const auto design = getCursorDesign(cursor);
        const auto load = [&](std::string_view set) -> std::optional<SVG> {
            const auto path = (getCursorSetDirectory() / set / design.file).generic_u8string();
            try {
                auto svg = SVG::load(std::string{path.begin(), path.end()});
                if (!svg.getPaints().empty()) {
                    return svg;
                }
            } catch (const std::runtime_error &) {
                return std::nullopt;
            }
            return std::nullopt;
        };
        auto svg = load(name);
        if (!svg && name != fallback) {
            svg = load(fallback);
        }
        if (!svg) {
            return {};
        }

        auto image = std::make_shared<CursorImage>(CursorImage{
            size,
            design.hotX * size / DEFAULT_CURSOR_SIZE,
            design.hotY * size / DEFAULT_CURSOR_SIZE,
            std::vector<std::uint32_t>(size * size)});
        constexpr int samples = 4;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                std::array<float, 4> sum{};
                for (int sy = 0; sy < samples; ++sy) {
                    for (int sx = 0; sx < samples; ++sx) {
                        const float px = (x + (sx + 0.5f) / samples) / size;
                        const float py = (y + (sy + 0.5f) / samples) / size;
                        std::array<float, 4> pixel{};
                        for (const auto &paint : svg->getPaints()) {
                            if (containsSVGPoint(*paint.shape, px, py)) {
                                const auto [r, g, b, a] = paint.color;
                                pixel = {
                                    r * a + pixel[0] * (1.0f - a),
                                    g * a + pixel[1] * (1.0f - a),
                                    b * a + pixel[2] * (1.0f - a),
                                    a + pixel[3] * (1.0f - a)};
                            }
                        }
                        for (std::size_t channel = 0; channel < sum.size(); ++channel) {
                            sum[channel] += pixel[channel];
                        }
                    }
                }
                const auto channel = [&](std::size_t index) {
                    return static_cast<std::uint32_t>(
                        std::lround(255.0f * std::clamp(sum[index] / (samples * samples), 0.0f, 1.0f)));
                };
                image->pixels[y * size + x] = (channel(3) << 24) | (channel(0) << 16) | (channel(1) << 8) | channel(2);
            }
        }
        entry->second = image;
        return entry->second;
    }
}
