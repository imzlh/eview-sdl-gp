struct GradientUniform
{
    float4 geometry0;
    float4 geometry1;
    float4 clip;
    float4 stop_colors[8];
    float4 stop_offsets[2];
};

Texture2D<float4> tex0 : register(t0, space2);
Texture2D<float4> tex1 : register(t1, space2);
Texture2D<float4> tex2 : register(t2, space2);
Texture2D<float4> tex3 : register(t3, space2);
SamplerState sampler0 : register(s0, space2);
SamplerState sampler1 : register(s1, space2);
SamplerState sampler2 : register(s2, space2);
SamplerState sampler3 : register(s3, space2);
ConstantBuffer<GradientUniform> gradient : register(b0, space3);

struct PixelInput
{
    float2 gradient_coord : TEXCOORD0;
    float4 vertex_color : TEXCOORD1;
};

float stop_offset(int index)
{
    return gradient.stop_offsets[index / 4][index % 4];
}

float4 color_at(float t, int count)
{
    if (count <= 1 || t <= stop_offset(0))
    {
        return gradient.stop_colors[0];
    }

    for (int i = 0; i < count - 1; ++i)
    {
        float left = stop_offset(i);
        float right = stop_offset(i + 1);
        if (right > left && t <= right)
        {
            float amount = saturate((t - left) / (right - left));
            return lerp(gradient.stop_colors[i], gradient.stop_colors[i + 1], amount);
        }
    }
    return gradient.stop_colors[count - 1];
}

bool radial_parameter(float2 p, out float t)
{
    float2 center_delta = gradient.geometry1.xy - gradient.geometry0.xy;
    float2 point_delta = p - gradient.geometry0.xy;
    float radius_delta = gradient.geometry1.z - gradient.geometry0.z;
    float a = dot(center_delta, center_delta) - radius_delta * radius_delta;
    float b = -2.0 * (dot(point_delta, center_delta)
                      + gradient.geometry0.z * radius_delta);
    float c = dot(point_delta, point_delta)
              - gradient.geometry0.z * gradient.geometry0.z;

    if (abs(a) < 1.0e-7)
    {
        if (abs(b) < 1.0e-7)
        {
            return false;
        }
        t = -c / b;
        return gradient.geometry0.z + t * radius_delta >= 0.0;
    }

    float discriminant = b * b - 4.0 * a * c;
    if (discriminant < 0.0)
    {
        return false;
    }

    float root = sqrt(discriminant);
    float t0 = (-b - root) / (2.0 * a);
    float t1 = (-b + root) / (2.0 * a);
    bool valid0 = gradient.geometry0.z + t0 * radius_delta >= 0.0;
    bool valid1 = gradient.geometry0.z + t1 * radius_delta >= 0.0;
    if (!valid0 && !valid1)
    {
        return false;
    }
    t = valid0 && valid1 ? max(t0, t1) : (valid0 ? t0 : t1);
    return true;
}

float4 main(PixelInput input) : SV_Target0
{
    if (gradient.geometry0.w < -1.0)
    {
        float2 uv = float2(0.0, 0.0);
        return tex0.Sample(sampler0, uv) + tex1.Sample(sampler1, uv)
               + tex2.Sample(sampler2, uv) + tex3.Sample(sampler3, uv);
    }

    float t;
    if (gradient.geometry1.w < 0.5)
    {
        float2 axis = gradient.geometry1.xy - gradient.geometry0.xy;
        float axis_length = dot(axis, axis);
        t = axis_length > 0.0
                ? dot(input.gradient_coord - gradient.geometry0.xy, axis) / axis_length
                : 0.0;
    }
    else if (!radial_parameter(input.gradient_coord, t))
    {
        discard;
    }

    bool last_segment = gradient.clip.z > 0.5;
    if (t < gradient.clip.x
        || (last_segment ? t > gradient.clip.y : t >= gradient.clip.y))
    {
        discard;
    }

    int count = int(gradient.geometry0.w + 0.5);
    return color_at(t, count) * input.vertex_color;
}
