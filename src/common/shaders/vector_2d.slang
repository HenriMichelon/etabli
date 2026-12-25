struct Primitive {
    float2 origin;
    float2 axisX;
    float2 axisY;
    float2 padding;
    float4 color;
    float4 shape;
};

#ifdef __SPIRV__
[[vk::push_constant]] ConstantBuffer<Primitive> primitive;
#else
ConstantBuffer<Primitive> primitive : register(b0, space0);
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
    float2 uv = corners[vertex];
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
    if (distance > 0.0 || (border > 0.0 && distance < -border)) {
        discard;
    }
    return primitive.color;
}
