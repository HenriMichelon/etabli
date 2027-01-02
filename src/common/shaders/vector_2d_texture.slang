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

struct Quad {
    float2 origin;
    float2 size;
    float2 uv0;
    float2 uv1;
    float4 color;
    float2 distanceRange;
    float threshold;
    float glyphEdgeWidth;
};

#ifdef __SPIRV__
[[vk::push_constant]] ConstantBuffer<Quad> quad;
[[vk::binding(0, 0)]] Texture2D<float4> image : register(t0, space0);
[[vk::binding(0, 1)]] SamplerState imageSampler : register(s0, space1);
#else
ConstantBuffer<Quad> quad : register(b0, space2);
Texture2D<float4> image : register(t0, space0);
SamplerState imageSampler : register(s0, space1);
#endif

struct VertexOutput {
    float4 position : SV_Position;
    float2 uv : TEXCOORD;
};

VertexOutput vertexMain(uint vertex : SV_VertexID) {
    static const float2 corners[] = {
        float2(0, 0), float2(1, 0), float2(0, 1),
        float2(0, 1), float2(1, 0), float2(1, 1)
    };
    float2 corner = corners[vertex];
    float2 position = quad.origin + corner * quad.size;
    VertexOutput output;
    output.position = float4(2.0 * (position / 1000.0 - 0.5), 0, 1);
    output.uv = lerp(quad.uv0, quad.uv1, corner);
    return output;
}

float4 fragmentMain(VertexOutput input) : SV_Target {
    const float4 texel = image.Sample(imageSampler, input.uv);
    if (quad.glyphEdgeWidth == 0.0) {
        return texel * quad.color;
    }

    const float distance = max(min(texel.r, texel.g), min(max(texel.r, texel.g), texel.b));
    const float2 pixelsPerUv = 1.0 / max(fwidth(input.uv), 1.0e-6);
    const float pixelRange = max(0.5 * dot(quad.distanceRange, pixelsPerUv), 1.0);
    const float coverage = saturate((distance - quad.threshold) * pixelRange / quad.glyphEdgeWidth + 0.5);
    return float4(quad.color.rgb, quad.color.a * coverage);
}
