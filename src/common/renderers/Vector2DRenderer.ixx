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

export module etabli.renderers.vector_2d;

export import vireo;
export import etabli.geometry_2d;
import std;
import etabli.event_handler_manager;
import etabli.resources.font;
import etabli.resources.image;
import etabli.resources.svg;

export namespace etabli {

    constexpr float VECTOR_2D_SCREEN_SIZE{1000.0f};

    // Coordinates start at the bottom left and span 0 to 1000 horizontally.
    // Widths, radii and borders use vertical units.
    class Vector2DRenderer {
    public:
        Vector2DRenderer(
            const vireo::Vireo &device,
            vireo::ImageFormat outputFormat,
            float canvasHeight = VECTOR_2D_SCREEN_SIZE);

        void resize(
            const vireo::Extent &extent,
            float canvasHeight = 0.0f,
            float canvasWidth = 0.0f);
        float getCanvasHeight() const { return canvasHeight; }
        float getCanvasWidth() const { return canvasWidth; }
        float getAspectRatio() const { return aspectRatio; }
        Point2D getPixelSize() const { return pixelSize; }

        void setPenColor(Color color) { penColor = color; }
        void setTranslate(Point2D offset) { translation = offset; }
        void setTransparency(float alpha) { transparency = alpha; }

        // Clears recorded primitives. Render can replay them until the next beginDraw.
        void beginDraw();
        EventId beginDraw(
            EventId session,
            std::uint32_t layer);
        void replaySession(EventId session);
        void clearSession(EventId session);
        void endDraw() { recording = nullptr; }
        void drawLine(
            Point2D start,
            Point2D end,
            float width = 0);
        void drawRect(const Rect &rect);
        void drawRect(
            float x,
            float y,
            float width,
            float height) {
            drawRect({x, y, width, height});
        }
        void drawImage(
            const Rect &rect,
            const Image &image);
        void drawSVG(
            const SVG &svg,
            const Rect &rect,
            float border = 0,
            bool usePaint = false);
        void drawText(
            const std::string &text,
            const Font &font,
            float scale,
            float x,
            float y,
            TextDirection direction = TextDirection::AUTO);
        void drawText(
            const std::string &text,
            const Font &font,
            float scale,
            float x,
            float y,
            const Rect &clip,
            TextDirection direction = TextDirection::AUTO);
        void drawCircle(
            Point2D center,
            float radius,
            float borderWidth = 0);
        void drawRoundedRect(
            const Rect &rect,
            float cornerRadius,
            float borderWidth = 0);

        // Call inside an active color pass with the configured format and extent.
        // Keep the renderer alive until all submissions using it have completed.
        void render(vireo::CommandList &commands) const;

    private:
        struct Primitive {
            Point2D origin, axisX, axisY;
            Point2D pixelSize{};
            Color color;
            float halfWidth, halfHeight, radius, border;
        };
        static_assert(sizeof(Primitive) == 64);
        static constexpr vireo::PushConstantsDesc constants{.size = sizeof(Primitive)};

        struct TextureConstants {
            Point2D origin, size, uv0, uv1;
            Color color;
            Point2D distanceRange;
            float threshold;
            float glyphEdgeWidth;
        };
        static_assert(sizeof(TextureConstants) == 64);
        static constexpr vireo::PushConstantsDesc textureConstants{.size = sizeof(TextureConstants)};

        struct TextureBinding {
            std::shared_ptr<const vireo::Image> image;
            std::shared_ptr<const vireo::DescriptorLayout> layout;
            std::shared_ptr<const vireo::DescriptorSet> descriptor;
        };

        struct TexturedQuad {
            TextureConstants constants;
            std::shared_ptr<const TextureBinding> texture;
        };
        using Draw = std::variant<Primitive, TexturedQuad>;

        struct Session {
            std::uint32_t layer{};
            std::vector<Draw> primitives;
        };

        std::shared_ptr<const vireo::Vireo> device;
        std::shared_ptr<vireo::PipelineResources> resources;
        std::shared_ptr<vireo::GraphicPipeline> pipeline;
        std::shared_ptr<vireo::DescriptorLayout> imageLayout;
        std::shared_ptr<vireo::DescriptorLayout> samplerLayout;
        std::shared_ptr<vireo::Sampler> sampler;
        std::shared_ptr<vireo::DescriptorSet> samplerSet;
        std::shared_ptr<vireo::PipelineResources> textureResources;
        std::shared_ptr<vireo::GraphicPipeline> texturePipeline;
        std::map<EventId, std::weak_ptr<const TextureBinding>> bindings;
        std::vector<Draw> primitives;
        vireo::Extent extent{};
        Point2D pixelSize{};
        Point2D translation{};
        Color penColor{};
        float canvasHeight;
        float canvasWidth{VECTOR_2D_SCREEN_SIZE};
        float aspectRatio{1};
        float transparency{};
        std::map<EventId, Session> sessions;
        std::vector<EventId> frameSessions;
        EventId nextSession = 1;
        Session *recording = nullptr;

        void addTexturedQuad(
            const Image &image,
            const Rect &rect,
            Point2D uv0,
            Point2D uv1,
            const FontParams *font = nullptr);

        void addQuad(
            Point2D origin,
            Point2D axisX,
            Point2D axisY,
            float halfWidth,
            float halfHeight,
            float radius,
            float border);
    };
}
