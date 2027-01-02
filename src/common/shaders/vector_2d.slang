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

struct Primitive {
    float2 origin;
    float2 axisX;
    float2 axisY;
    float2 pixelSize;
    float4 color;
    float4 shape;
};

#ifdef __SPIRV__
[[vk::push_constant]] ConstantBuffer<Primitive> primitive;
#else
ConstantBuffer<Primitive> primitive : register(
                                          b0,
                                          space0);
#endif

struct VertexOutput {
    float4 position : SV_Position;
    float2 uv : TEXCOORD;
};

VertexOutput vertexMain(uint vertex : SV_VertexID) {
    static const float2 corners[] =
        {float2(0, 0), float2(1, 0), float2(0, 1), float2(0, 1), float2(1, 0), float2(1, 1)};
    // Leave room for coverage outside the mathematical edge.
    float2 axisLengthPixels = float2(
        length(primitive.axisX / primitive.pixelSize),
        length(primitive.axisY / primitive.pixelSize));
    float2 uv = corners[vertex] + (2.0 * corners[vertex] - 1.0) / max(axisLengthPixels, 1e-5);
    float2 pos = primitive.origin + uv.x * primitive.axisX + uv.y * primitive.axisY;
    VertexOutput output;
    output.position = float4(2.0 * (pos / 1000.0 - 0.5), 0, 1);
    output.uv = uv;
    return output;
}

float4 fragmentMain(VertexOutput input) : SV_Target {
    float2 halfSize = primitive.shape.xy;
    float radius = primitive.shape.z;
    float border = primitive.shape.w;
    float2 p = (2.0 * input.uv - 1.0) * halfSize;
    float2 q = abs(p) - halfSize + radius;
    float distance = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
    float halfWidth = 0.5 * max(fwidth(distance), 1e-5);
    float coverage = 1.0 - smoothstep(-halfWidth, halfWidth, distance);
    if (border > 0.0) {
        coverage *= smoothstep(-border - halfWidth, -border + halfWidth, distance);
    }
    return float4(primitive.color.rgb, primitive.color.a * coverage);
}
