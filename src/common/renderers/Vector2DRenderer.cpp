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

module etabli.renderers.vector_2d;

import std;
import etabli.resources.font;
import etabli.resources.image;
import etabli.resources.svg;
import etabli.utils;

namespace etabli {

    Vector2DRenderer::Vector2DRenderer(
        const vireo::Vireo &device,
        const vireo::ImageFormat outputFormat,
        const float canvasHeight)
        : device{device.shared_from_this()},
          canvasHeight{canvasHeight} {
        if (!std::isfinite(canvasHeight) || canvasHeight <= 0.0f) {
            throw std::invalid_argument("Invalid renderer canvas height");
        }
        const auto shaderDirectory = getResourceDirectory() / "shaders";
        const auto loadShader = [&](const std::string &name) {
            const auto extension = device.getBackend() == vireo::Backend::DIRECTX ? ".dxil" : ".spv";
            const auto path = shaderDirectory / (name + extension);
            std::ifstream input{path, std::ios::binary | std::ios::ate};
            const auto size = input.tellg();
            if (size <= 0) {
                throw std::runtime_error("Cannot open compiled shader " + name);
            }
            std::vector<char> data(static_cast<std::size_t>(size));
            if (!input.seekg(0).read(data.data(), static_cast<std::streamsize>(data.size()))) {
                throw std::runtime_error("Cannot read compiled shader " + name);
            }
            return device.createShaderModule(data, name);
        };
        resources = device.createPipelineResources({}, constants, "Vector 2D resources");
        pipeline = device.createGraphicPipeline(
            {
                .resources = resources,
                .colorRenderFormats = {outputFormat},
                .colorBlendDesc =
                    {{.blendEnable = true, .dstAlphaBlendFactor = vireo::BlendFactor::ONE_MINUS_SRC_ALPHA}},
                .vertexShader = loadShader("vector_2d.vert"),
                .fragmentShader = loadShader("vector_2d.frag"),
            },
            "Vector 2D");

        imageLayout = device.createDescriptorLayout("Vector 2D image layout");
        imageLayout->add(0, vireo::DescriptorType::SAMPLED_IMAGE).build();
        samplerLayout = device.createSamplerDescriptorLayout("Vector 2D sampler layout");
        samplerLayout->add(0, vireo::DescriptorType::SAMPLER).build();
        sampler = device.createSampler(
            vireo::Filter::LINEAR,
            vireo::Filter::LINEAR,
            vireo::AddressMode::CLAMP_TO_EDGE,
            vireo::AddressMode::CLAMP_TO_EDGE,
            vireo::AddressMode::CLAMP_TO_EDGE,
            0,
            0,
            false);
        samplerSet = device.createDescriptorSet(samplerLayout, "Vector 2D sampler");
        samplerSet->update(0, sampler);
        textureResources = device.createPipelineResources(
            {imageLayout, samplerLayout},
            textureConstants,
            "Vector 2D texture resources");
        texturePipeline = device.createGraphicPipeline(
            {
                .resources = textureResources,
                .colorRenderFormats = {outputFormat},
                .colorBlendDesc =
                    {{.blendEnable = true, .dstAlphaBlendFactor = vireo::BlendFactor::ONE_MINUS_SRC_ALPHA}},
                .vertexShader = loadShader("vector_2d_texture.vert"),
                .fragmentShader = loadShader("vector_2d_texture.frag"),
            },
            "Vector 2D texture");
    }

    void Vector2DRenderer::beginDraw() {
        primitives.clear();
        frameSessions.clear();
        std::erase_if(bindings, [](const auto &entry) { return entry.second.expired(); });
        recording = nullptr;
    }

    EventId Vector2DRenderer::beginDraw(
        EventId id,
        std::uint32_t layer) {
        if (id == INVALID_EVENT_ID) {
            id = nextSession++;
        }
        recording = &sessions[id];
        recording->layer = layer;
        recording->primitives.clear();
        frameSessions.push_back(id);
        return id;
    }

    void Vector2DRenderer::replaySession(EventId id) {
        if (id != INVALID_EVENT_ID) {
            frameSessions.push_back(id);
        }
    }

    void Vector2DRenderer::clearSession(EventId id) {
        if (const auto session = sessions.find(id); session != sessions.end()) {
            if (recording == &session->second) {
                recording = nullptr;
            }
            sessions.erase(session);
        }
        std::erase(frameSessions, id);
    }

    void Vector2DRenderer::resize(
        const vireo::Extent &size,
        const float canvasHeight,
        const float canvasWidth) {
        if (canvasHeight > 0.0f) {
            this->canvasHeight = canvasHeight;
        }
        if (canvasWidth > 0.0f) {
            this->canvasWidth = canvasWidth;
        }
        extent = size;
        pixelSize = {};
        aspectRatio = 1;
        if (size.width && size.height) {
            pixelSize = {this->canvasWidth / size.width, this->canvasHeight / size.height};
            aspectRatio = pixelSize.y / pixelSize.x;
        }
    }

    void Vector2DRenderer::addQuad(
        const Point2D origin,
        const Point2D axisX,
        const Point2D axisY,
        const float halfWidth,
        const float halfHeight,
        const float radius,
        const float border) {
        auto color = penColor;
        color.a = std::clamp(color.a - transparency, 0.0f, 1.0f);
        auto &target = recording ? recording->primitives : primitives;
        target.emplace_back(
            Primitive{
                .origin = {origin.x + translation.x, origin.y + translation.y},
                .axisX = axisX,
                .axisY = axisY,
                .color = color,
                .halfWidth = halfWidth,
                .halfHeight = halfHeight,
                .radius = radius,
                .border = border,
            });
    }

    void Vector2DRenderer::drawLine(
        const Point2D start,
        const Point2D end,
        const float width) {
        const auto half = (width > 0 ? width : pixelSize.y) / 2;
        const auto dx = (end.x - start.x) * aspectRatio;
        const auto dy = end.y - start.y;
        const auto length = std::hypot(dx, dy);
        if (length <= 0 || half <= 0) {
            return;
        }
        const auto capX = dx * half / length;
        const auto capY = dy * half / length;
        const auto offsetX = -capY;
        const auto offsetY = capX;
        addQuad(
            {start.x - (capX + offsetX) / aspectRatio, start.y - capY - offsetY},
            {(dx + 2 * capX) / aspectRatio, dy + 2 * capY},
            {2 * offsetX / aspectRatio, 2 * offsetY},
            length / 2 + half,
            half,
            half,
            0);
    }

    void Vector2DRenderer::drawRect(const Rect &rect) { drawRoundedRect(rect, 0); }

    void Vector2DRenderer::drawCircle(
        const Point2D center,
        const float radius,
        const float borderWidth) {
        const auto radiusX = radius / aspectRatio;
        drawRoundedRect({center.x - radiusX, center.y - radius, 2 * radiusX, 2 * radius}, radius, borderWidth);
    }

    void Vector2DRenderer::drawRoundedRect(
        const Rect &rect,
        const float cornerRadius,
        const float borderWidth) {
        if (rect.width <= 0 || rect.height <= 0) {
            return;
        }
        const auto halfWidth = rect.width * aspectRatio / 2;
        const auto halfHeight = rect.height / 2;
        const auto limit = std::min(halfWidth, halfHeight);
        addQuad(
            {rect.x, rect.y},
            {rect.width, 0},
            {0, rect.height},
            halfWidth,
            halfHeight,
            std::clamp(cornerRadius, 0.0f, limit),
            std::clamp(borderWidth, 0.0f, limit));
    }

    void Vector2DRenderer::render(vireo::CommandList &commands) const {
        if ((primitives.empty() && frameSessions.empty()) || !extent.width || !extent.height) {
            return;
        }
        commands.setViewport({static_cast<float>(extent.width), static_cast<float>(extent.height)});
        commands.setScissors({extent.width, extent.height});

        const vireo::GraphicPipeline *boundPipeline = nullptr;
        bool textureResourcesRetained = false;
        bool solidResourcesRetained = false;
        const TextureBinding *boundTexture = nullptr;
        const auto scaleX = VECTOR_2D_SCREEN_SIZE / canvasWidth;
        const auto scaleY = VECTOR_2D_SCREEN_SIZE / canvasHeight;
        const auto drawPrimitives = [&](const std::vector<Draw> &items) {
            for (const auto &draw : items) {
                if (const auto *solid = std::get_if<Primitive>(&draw)) {
                    if (boundPipeline != pipeline.get()) {
                        commands.bindPipeline(*pipeline);
                        boundPipeline = pipeline.get();
                        boundTexture = nullptr;
                    }
                    if (!solidResourcesRetained) {
                        commands.keepAlive(pipeline);
                        commands.keepAlive(resources);
                        solidResourcesRetained = true;
                    }
                    auto primitive = *solid;
                    primitive.origin.x *= scaleX;
                    primitive.axisX.x *= scaleX;
                    primitive.axisY.x *= scaleX;
                    primitive.origin.y *= scaleY;
                    primitive.axisX.y *= scaleY;
                    primitive.axisY.y *= scaleY;
                    primitive.pixelSize = {pixelSize.x * scaleX, pixelSize.y * scaleY};
                    commands.pushConstants(resources, constants, &primitive);
                } else {
                    const auto &quad = std::get<TexturedQuad>(draw);
                    if (boundPipeline != texturePipeline.get()) {
                        commands.bindPipeline(*texturePipeline);
                        commands.bindDescriptor(samplerSet, 1);
                        boundPipeline = texturePipeline.get();
                    }
                    if (!textureResourcesRetained) {
                        commands.keepAlive(texturePipeline);
                        commands.keepAlive(textureResources);
                        commands.keepAlive(samplerLayout);
                        commands.keepAlive(samplerSet);
                        commands.keepAlive(sampler);
                        textureResourcesRetained = true;
                    }
                    if (boundTexture != quad.texture.get()) {
                        commands.bindDescriptor(quad.texture->descriptor, 0);
                        commands.keepAlive(quad.texture);
                        boundTexture = quad.texture.get();
                    }
                    auto texture = quad.constants;
                    texture.origin.x *= scaleX;
                    texture.size.x *= scaleX;
                    texture.origin.y *= scaleY;
                    texture.size.y *= scaleY;
                    commands.pushConstants(textureResources, textureConstants, &texture);
                }
                commands.draw(6);
            }
        };
        drawPrimitives(primitives);

        std::vector<const Session *> ordered;
        for (auto id : frameSessions) {
            if (const auto session = sessions.find(id); session != sessions.end()) {
                ordered.push_back(&session->second);
            }
        }
        std::ranges::stable_sort(ordered, {}, [](const Session *session) { return session->layer; });
        for (const auto *session : ordered) {
            drawPrimitives(session->primitives);
        }
    }

    void Vector2DRenderer::addTexturedQuad(
        const Image &image,
        const Rect &rect,
        Point2D uv0,
        Point2D uv1,
        const FontParams *font) {
        auto &cached = bindings[image.id];
        auto binding = cached.lock();
        if (!binding) {
            auto descriptor = device->createDescriptorSet(imageLayout, "Vector 2D sampled image");
            descriptor->update(0, image.getTexture(), true);
            binding = std::make_shared<TextureBinding>(image.getTexture(), imageLayout, std::move(descriptor));
            cached = binding;
        }

        auto color = penColor;
        color.a = std::clamp(color.a - transparency, 0.0f, 1.0f);
        auto &target = recording ? recording->primitives : primitives;
        target.emplace_back(
            TexturedQuad{
                TextureConstants{
                    .origin = {rect.x + translation.x, rect.y + translation.y},
                    .size = {rect.width, rect.height},
                    .uv0 = uv0,
                    .uv1 = uv1,
                    .color = color,
                    .distanceRange = font ? font->pxRange : Point2D{},
                    .threshold = font ? font->threshold : 0.0f,
                    .glyphEdgeWidth = font ? font->sdfEdgeWidth : 0.0f,
                },
                std::move(binding),
            });
    }

    void Vector2DRenderer::drawText(
        const std::string &text,
        const Font &font,
        float scale,
        float x,
        float y,
        TextDirection direction) {
        drawText(text, font, scale, x, y, {-translation.x, -translation.y, canvasWidth, canvasHeight}, direction);
    }

    void Vector2DRenderer::drawText(
        const std::string &text,
        const Font &font,
        float scale,
        float x,
        float y,
        const Rect &clip,
        TextDirection direction) {
        scale *= font.getFontSize();
        if (scale <= 0 || clip.width <= 0 || clip.height <= 0) return;
        const auto &atlas = font.getAtlas();
        y -= scale * font.getDescender();
        for (const auto &glyph : font.shape(text, direction)) {
            const auto &info = font.getGlyphInfo(glyph.index);
            const auto &plane = info.planeBounds;
            const Rect glyphRect{
                x + scale * (plane.left + glyph.xOffset) / aspectRatio,
                y + scale * (plane.bottom + glyph.yOffset),
                scale * (plane.right - plane.left) / aspectRatio,
                scale * (plane.top - plane.bottom)};
            x += scale * glyph.advance / aspectRatio;
            if (glyphRect.width <= 0 || glyphRect.height <= 0 || !glyphRect.intersects(clip)) continue;
            Rect area;
            area.intersect(glyphRect, clip);
            const auto u = [&](float column) {
                return std::lerp(info.uv0.x, info.uv1.x, (column - glyphRect.x) / glyphRect.width);
            };
            const auto v = [&](float row) {
                return 1.0f - std::lerp(info.uv1.y, info.uv0.y, (row - glyphRect.y) / glyphRect.height);
            };
            addTexturedQuad(
                atlas,
                area,
                {u(area.x), v(area.y)},
                {u(area.x + area.width), v(area.y + area.height)},
                &font.getFontParams());
        }
    }

    void Vector2DRenderer::drawImage(
        const Rect &rect,
        const Image &image) {
        if (rect.width > 0 && rect.height > 0) {
            addTexturedQuad(image, rect, {0, 1}, {1, 0});
        }
    }

    void Vector2DRenderer::drawSVG(
        const SVG &svg,
        const Rect &rect,
        float border,
        bool usePaint) {
        if (svg.isEmpty() || rect.width <= 0 || rect.height <= 0 || pixelSize.y <= 0) return;
        if (usePaint && !svg.getPaints().empty()) {
            const auto color = penColor;
            for (const auto &paint : svg.getPaints()) {
                penColor = paint.currentColor ? color.withAlpha(color.a * paint.color.a)
                                              : paint.color.withAlpha(color.a * paint.color.a);
                drawSVG(*paint.shape, rect, border);
            }
            penColor = color;
            return;
        }
        const auto stroke = border > 0 ? border : svg.getStrokeWidth() * rect.height;
        if (stroke > 0) {
            for (const auto &segment : svg.getSegments()) {
                drawLine(
                    {rect.x + segment.x0 * rect.width, rect.y + (1 - segment.y0) * rect.height},
                    {rect.x + segment.x1 * rect.width, rect.y + (1 - segment.y1) * rect.height},
                    stroke);
            }
            return;
        }

        Rect area;
        area.intersect(rect, {-translation.x, -translation.y, canvasWidth, canvasHeight});
        std::vector<std::pair<float, int>> crossings;
        for (float row = area.y; row < area.y + area.height; row += pixelSize.y) {
            const auto height = std::min(pixelSize.y, area.y + area.height - row);
            const auto y = 1 - (row + height / 2 - rect.y) / rect.height;
            crossings.clear();
            for (const auto &segment : svg.getSegments()) {
                if ((segment.y0 > y) != (segment.y1 > y)) {
                    const auto x = std::lerp(segment.x0, segment.x1, (y - segment.y0) / (segment.y1 - segment.y0));
                    crossings.emplace_back(rect.x + x * rect.width, segment.y0 < segment.y1 ? 1 : -1);
                }
            }
            std::ranges::sort(crossings);
            int winding = 0;
            auto left = area.x;
            for (const auto &[crossing, change] : crossings) {
                const auto right = std::clamp(crossing, area.x, area.x + area.width);
                const auto inside = svg.getFillRule() == SVGFillRule::EVEN_ODD ? winding % 2 != 0 : winding != 0;
                if (inside && right > left) {
                    drawRect(left, row, right - left, height);
                }
                winding += change;
                left = right;
            }
        }
    }
}
