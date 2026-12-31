struct PatternUniform
{
    float4 image_and_repeat;
};

Texture2D<float4> tex0 : register(t0, space2);
SamplerState sampler0 : register(s0, space2);
ConstantBuffer<PatternUniform> pattern : register(b0, space3);

struct PixelInput
{
    float2 pattern_coord : TEXCOORD0;
    float4 vertex_color : TEXCOORD1;
};

float4 main(PixelInput input) : SV_Target0
{
    float2 size = pattern.image_and_repeat.xy;
    bool repeat_x = pattern.image_and_repeat.z > 0.5;
    bool repeat_y = pattern.image_and_repeat.w > 0.5;
    float2 coord = input.pattern_coord;
    if ((!repeat_x && (coord.x < 0.0 || coord.x >= size.x)) ||
        (!repeat_y && (coord.y < 0.0 || coord.y >= size.y)))
        discard;
    if (repeat_x) {
        coord.x -= size.x * floor(coord.x / size.x);
    }
    if (repeat_y) {
        coord.y -= size.y * floor(coord.y / size.y);
    }
    return tex0.Sample(sampler0, coord / size) * input.vertex_color;
}
