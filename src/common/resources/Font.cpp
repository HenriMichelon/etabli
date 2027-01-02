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
#include <hb-ot.h>
#include <hb.h>
#include <unicode/ubidi.h>
#include <unicode/ubrk.h>
#include <unicode/uloc.h>
#include <unicode/utf16.h>
#include <unicode/utf8.h>
module etabli.resources.font;

import std;
import vireo;
import etabli.context;
import etabli.json;

namespace etabli {
    struct Font::ShapingFont {
        std::unique_ptr<hb_font_t, decltype(&hb_font_destroy)> font;

        ShapingFont(
            std::span<const char> data,
            std::uint32_t size)
            : font{
                  nullptr,
                  hb_font_destroy} {
            if (data.size() > std::numeric_limits<unsigned int>::max() || size > std::numeric_limits<int>::max() / 64) {
                throw std::invalid_argument("Font data or atlas size exceeds HarfBuzz limits");
            }
            const auto blob = std::unique_ptr<hb_blob_t, decltype(&hb_blob_destroy)>{
                hb_blob_create(
                    data.data(),
                    static_cast<unsigned int>(data.size()),
                    HB_MEMORY_MODE_READONLY,
                    nullptr,
                    nullptr),
                hb_blob_destroy};
            const auto face = std::unique_ptr<hb_face_t, decltype(&hb_face_destroy)>{
                hb_face_create(blob.get(), 0),
                hb_face_destroy};
            if (hb_face_get_glyph_count(face.get()) == 0) {
                throw std::invalid_argument("Invalid font face");
            }
            font.reset(hb_font_create(face.get()));
            hb_ot_font_set_funcs(font.get());
            const auto scale = static_cast<int>(size * 64);
            hb_font_set_scale(font.get(), scale, scale);
        }
    };

    namespace {
        std::vector<char> readFontFile(const std::filesystem::path &path) {
            std::ifstream file{path, std::ios::binary};
            if (!file) {
                throw std::runtime_error("Cannot open font resource " + path.string());
            }
            file.exceptions(std::ios::badbit);
            return {std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
        }
    }

    float Font::getWidth(
        const char c,
        const float fontScale) {
        return getSize(std::string(1, c), fontScale).x;
    }

    Point2D Font::getSize(
        const std::string &text,
        const float fontScale) {
        return getSize(text, fontScale, TextDirection::AUTO);
    }

    void Font::getSize(
        const std::string &text,
        const float fontScale,
        float &width,
        float &height) {
        getSize(text, fontScale, width, height, TextDirection::AUTO);
    }

    Point2D Font::getSize(
        const std::string &text,
        const float fontScale,
        const TextDirection direction) {
        float w, h;
        getSize(text, fontScale, w, h, direction);
        return {w, h};
    }

    void Font::getSize(
        const std::string &text,
        const float fontScale,
        float &width,
        float &height,
        const TextDirection direction) {
        width = 0.0f;
        for (const auto &glyph : shape(text, direction)) {
            width += glyph.advance * fontScale * size;
        }
        height = fontScale * lineHeight * size;
    }

    std::shared_ptr<Font> Font::clone() { return std::make_shared<Font>(*this); }

    Font::Font(const Font &font)
        : path{font.path},
          atlas{font.atlas},
          size{font.size},
          ascender{font.ascender},
          descender{font.descender},
          lineHeight{font.lineHeight},
          params{font.params},
          fontData{font.fontData},
          glyphs{font.glyphs} {
        loadFace();
    }

    Font::Font(const std::string &path)
        : path{path},
          atlas{loadAtlas(
              readFontFile(path + ".png"),
              path)} {
        std::ifstream metadata{path + ".json"};
        if (!metadata) {
            throw std::runtime_error("Cannot open font atlas metadata " + path + ".json");
        }
        loadMetadata(metadata);
        const auto ttfPath = path + ".ttf";
        fontData = readFontFile(std::filesystem::exists(ttfPath) ? ttfPath : path + ".otf");
        loadFace();
    }

    Font::Font(
        std::span<const char> fontData,
        std::string_view atlasMetadata,
        std::span<const char> atlasImage,
        const std::string &name)
        : path{name},
          atlas{loadAtlas(
              atlasImage,
              name)},
          fontData{
              fontData.begin(),
              fontData.end()} {
        auto stream = std::istringstream{std::string{atlasMetadata}};
        loadMetadata(stream);
        loadFace();
    }

    std::shared_ptr<const Image> Font::loadAtlas(
        std::span<const char> data,
        const std::string &name) {
        return ctx().images.create(data, name + ".png", vireo::ImageFormat::R8G8B8A8_UNORM);
    }

    void Font::loadMetadata(std::istream &stream) {
        const auto document = JsonDocument::parse(stream);
        const auto root = document.getRoot();
        const auto readNumber = [&](const JsonValue &object, const std::string &key) {
            const auto value = object[key];
            if (!value.isNumber()) {
                throw std::invalid_argument("Invalid font metadata field " + key + " in " + path);
            }
            return value.getDouble();
        };
        const auto readUnsigned = [&](const JsonValue &object, const std::string &key) {
            const auto value = readNumber(object, key);
            if (value < 0 || value > std::numeric_limits<std::uint32_t>::max()) {
                throw std::invalid_argument("Font metadata field " + key + " is out of range in " + path);
            }
            return static_cast<std::uint32_t>(value);
        };
        const auto readFloat = [&](const JsonValue &object, const std::string &key) {
            return static_cast<float>(readNumber(object, key));
        };

        const auto atlas = root["atlas"];
        size = readUnsigned(atlas, "size");
        const auto atlasWidth = readUnsigned(atlas, "width");
        const auto atlasHeight = readUnsigned(atlas, "height");
        if (!size || atlasWidth != this->atlas->getWidth() || atlasHeight != this->atlas->getHeight()) {
            throw std::invalid_argument("Font atlas metadata does not match image " + path);
        }
        const auto pixelRange = readFloat(atlas, "distanceRange");
        params.pxRange = {pixelRange / atlasWidth, pixelRange / atlasHeight};

        const auto metrics = root["metrics"];
        lineHeight = readFloat(metrics, "lineHeight");
        ascender = readFloat(metrics, "ascender");
        descender = readFloat(metrics, "descender");

        const auto glyphList = root["glyphs"];
        if (!glyphList.isArray()) {
            throw std::invalid_argument("Expected a glyph array in font metadata " + path);
        }
        for (std::size_t index = 0; index < glyphList.getSize(); ++index) {
            const auto glyph = glyphList[index];
            auto glyphInfo = GlyphInfo{
                .index = readUnsigned(glyph, "index"),
                .advance = readFloat(glyph, "advance"),
            };
            if (glyph.contains("planeBounds") && glyph.contains("atlasBounds")) {
                const auto planeBounds = glyph["planeBounds"];
                glyphInfo.planeBounds.left = readFloat(planeBounds, "left");
                glyphInfo.planeBounds.right = readFloat(planeBounds, "right");
                glyphInfo.planeBounds.top = readFloat(planeBounds, "top");
                glyphInfo.planeBounds.bottom = readFloat(planeBounds, "bottom");

                const auto atlasBounds = glyph["atlasBounds"];
                const auto atlasLeft = readFloat(atlasBounds, "left");
                const auto atlasRight = readFloat(atlasBounds, "right");
                const auto atlasTop = readFloat(atlasBounds, "top");
                const auto atlasBottom = readFloat(atlasBounds, "bottom");
                glyphInfo.uv0 = {atlasLeft / atlasWidth, atlasTop / atlasHeight};
                glyphInfo.uv1 = {atlasRight / atlasWidth, atlasBottom / atlasHeight};
            }
            glyphs[glyphInfo.index] = glyphInfo;
        }
    }

    void Font::loadFace() { shapingFont = std::make_unique<ShapingFont>(fontData, size); }

    const Font::GlyphInfo &Font::getGlyphInfo(std::uint32_t index) const {
        if (const auto it = glyphs.find(index); it != glyphs.end()) {
            return it->second;
        }
        if (const auto it = glyphs.find(0); it != glyphs.end()) {
            return it->second;
        }
        static const GlyphInfo missing{};
        return missing;
    }

    Font::~Font() = default;

    void Font::setPxRange(const Point2D &range) { params.pxRange = range; }

    void Font::setOutlineColor(const Color &color) { params.outlineColor = color; }

    void Font::setOutlineBias(const float bias) { params.outlineBias = bias; }

    void Font::setOutlineWidthAbsolute(const float width) { params.outlineWidthAbsolute = width; }

    void Font::setOutlineWidthRelative(const float width) { params.outlineWidthRelative = width; }

    void Font::setOutlineBlur(const float blur) { params.outlineBlur = blur; }

    void Font::setOutlineThreshold(const float threshold) { params.threshold = threshold; }

    void Font::setRoundedOutline(const float roundedOutline) { params.roundedOutline = roundedOutline; }

    void Font::setRoundedInterior(const float roundedInterior) { params.roundedInterior = roundedInterior; }

    namespace {
        struct UnicodeText {
            std::vector<UChar> units;
            std::vector<std::uint32_t> bytes;
            explicit UnicodeText(const std::string &text) {
                if (text.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
                    throw std::length_error("Text is too large to shape");
                }
                std::int32_t i = 0;
                while (i < static_cast<std::int32_t>(text.size())) {
                    const auto begin = i;
                    UChar32 c;
                    U8_NEXT(text.data(), i, static_cast<std::int32_t>(text.size()), c);
                    if (c < 0) {
                        c = 0xfffd;
                    }
                    bytes.push_back(static_cast<std::uint32_t>(begin));
                    if (c > 0xffff) {
                        units.push_back(U16_LEAD(c));
                        bytes.push_back(static_cast<std::uint32_t>(begin));
                        units.push_back(U16_TRAIL(c));
                    } else {
                        units.push_back(static_cast<UChar>(c));
                    }
                }
                bytes.push_back(static_cast<std::uint32_t>(text.size()));
            }
        };

        void checkUnicode(const UErrorCode error) {
            if (U_FAILURE(error)) {
                throw std::runtime_error(std::string{"Unicode text layout: "} + u_errorName(error));
            }
        }
    }

    TextDirection Font::localeDirection(const std::string &locale) {
        return uloc_isRightToLeft(locale.c_str()) ? TextDirection::RTL : TextDirection::LTR;
    }

    std::vector<Font::TextRun> Font::visualRuns(
        const std::string &text,
        const TextDirection direction) {
        if (text.empty()) {
            return {};
        }
        const UnicodeText unicode{text};
        UErrorCode error = U_ZERO_ERROR;
        const auto bidi = std::unique_ptr<UBiDi, decltype(&ubidi_close)>(
            ubidi_openSized(static_cast<std::int32_t>(unicode.units.size()), 0, &error),
            ubidi_close);
        checkUnicode(error);
        const UBiDiLevel level = direction == TextDirection::AUTO  ? UBIDI_DEFAULT_LTR
                                 : direction == TextDirection::RTL ? 1
                                                                   : 0;
        ubidi_setPara(
            bidi.get(),
            unicode.units.data(),
            static_cast<std::int32_t>(unicode.units.size()),
            level,
            nullptr,
            &error);
        checkUnicode(error);
        const auto count = ubidi_countRuns(bidi.get(), &error);
        checkUnicode(error);
        std::vector<TextRun> runs;
        for (std::int32_t i = 0; i < count; ++i) {
            std::int32_t begin, length;
            const auto rtl = ubidi_getVisualRun(bidi.get(), i, &begin, &length) == UBIDI_RTL;
            runs.push_back(
                {unicode.bytes[begin], unicode.bytes[begin + length], rtl ? TextDirection::RTL : TextDirection::LTR});
        }
        return runs;
    }

    std::vector<std::uint32_t> Font::textBoundaries(const std::string &text) {
        if (text.empty()) {
            return {0};
        }
        const UnicodeText unicode{text};
        UErrorCode error = U_ZERO_ERROR;
        const auto iterator = std::unique_ptr<UBreakIterator, decltype(&ubrk_close)>(
            ubrk_open(
                UBRK_CHARACTER,
                "root",
                unicode.units.data(),
                static_cast<std::int32_t>(unicode.units.size()),
                &error),
            ubrk_close);
        checkUnicode(error);
        std::vector<std::uint32_t> boundaries;
        for (auto i = ubrk_first(iterator.get()); i != UBRK_DONE; i = ubrk_next(iterator.get())) {
            boundaries.push_back(unicode.bytes[i]);
        }
        return boundaries;
    }

    std::vector<Font::ShapedGlyph> Font::shape(
        const std::string &text,
        const TextDirection direction) const {
        std::vector<ShapedGlyph> result;
        for (const auto &run : visualRuns(text, direction)) {
            struct ScriptRun {
                std::uint32_t begin, end;
                hb_script_t script;
            };
            std::vector<ScriptRun> scripts;
            std::int32_t i = static_cast<std::int32_t>(run.begin);
            auto script = HB_SCRIPT_UNKNOWN;
            auto begin = run.begin;
            while (i < static_cast<std::int32_t>(run.end)) {
                const auto byte = static_cast<std::uint32_t>(i);
                UChar32 c;
                U8_NEXT(text.data(), i, static_cast<std::int32_t>(run.end), c);
                const auto next = hb_unicode_script(hb_unicode_funcs_get_default(), c < 0 ? 0xfffd : c);
                if (next == HB_SCRIPT_COMMON || next == HB_SCRIPT_INHERITED || next == HB_SCRIPT_UNKNOWN) {
                    continue;
                }
                if (script != HB_SCRIPT_UNKNOWN && script != next) {
                    scripts.push_back({begin, byte, script});
                    begin = byte;
                }
                script = next;
            }
            scripts.push_back({begin, run.end, script});
            const auto rtl = run.direction == TextDirection::RTL;
            if (rtl) {
                std::ranges::reverse(scripts);
            }
            for (const auto &segment : scripts) {
                const auto buffer = std::unique_ptr<hb_buffer_t, decltype(&hb_buffer_destroy)>(
                    hb_buffer_create(),
                    hb_buffer_destroy);
                hb_buffer_add_utf8(
                    buffer.get(),
                    text.data(),
                    static_cast<int>(text.size()),
                    segment.begin,
                    static_cast<int>(segment.end - segment.begin));
                hb_buffer_set_direction(buffer.get(), rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
                hb_buffer_set_script(buffer.get(), segment.script);
                hb_buffer_guess_segment_properties(buffer.get());
                hb_shape(shapingFont->font.get(), buffer.get(), nullptr, 0);
                unsigned count = 0;
                const auto info = hb_buffer_get_glyph_infos(buffer.get(), &count);
                const auto positions = hb_buffer_get_glyph_positions(buffer.get(), &count);
                std::vector<std::uint32_t> ends{segment.end};
                for (unsigned j = 0; j < count; ++j) {
                    ends.push_back(info[j].cluster);
                }
                std::ranges::sort(ends);
                const auto em = 1.0f / (64.0f * size);
                for (unsigned j = 0; j < count; ++j) {
                    const auto end = *std::upper_bound(ends.begin(), ends.end(), info[j].cluster);
                    result.push_back(
                        {info[j].codepoint,
                         info[j].cluster,
                         end,
                         positions[j].x_advance * em,
                         positions[j].x_offset * em,
                         positions[j].y_offset * em,
                         rtl});
                }
            }
        }
        return result;
    }

    std::vector<Font::Caret> Font::caretPositions(
        const std::string &text,
        const TextDirection direction) const {
        const auto glyphs = shape(text, direction);
        const auto boundaries = textBoundaries(text);
        if (glyphs.empty()) {
            return {{0, 0.0f}};
        }
        std::vector<Caret> carets;
        float x = 0.0f;
        for (std::size_t i = 0; i < glyphs.size();) {
            const auto &glyph = glyphs[i];
            float advance = 0;
            auto j = i;
            while (j < glyphs.size() && glyphs[j].begin == glyph.begin && glyphs[j].end == glyph.end) {
                advance += glyphs[j++].advance;
            }
            const auto first = std::lower_bound(boundaries.begin(), boundaries.end(), glyph.begin);
            const auto last = std::upper_bound(boundaries.begin(), boundaries.end(), glyph.end);
            const auto intervals = std::distance(first, last) - 1;
            for (auto b = first; b != last; ++b) {
                const auto fraction = intervals > 0 ? static_cast<float>(std::distance(first, b)) / intervals : 0.0f;
                carets.push_back({*b, x + advance * (glyph.rtl ? 1.0f - fraction : fraction)});
            }
            x += advance;
            i = j;
        }
        return carets;
    }
}
