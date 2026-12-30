// Liquid glass panel shader (Shader Model 5.0, Direct3D 11).
//
// One draw call = one rounded glass panel plus its soft shadow. The panel is
// treated as a real slab with a curved rim: the surface normal comes from the
// rim's profile, a view ray is refracted through it with Snell's law, and the
// backdrop is sampled where that ray lands. The backdrop is therefore bent,
// and blur is a separate, optional step on top.
//
// web/index.html holds a GLSL port of the same maths: keep the two in step.

cbuffer Glass : register(b0)
{
    float4 gRect;    // centre.xy, half size.xy          (surface pixels)
    float4 gShape;   // corner radius, rim width, refraction, dispersion
    float4 gOptic;   // blur radius, saturation, magnify, opacity
    float4 gTint;    // rgb, amount
    float4 gLight;   // pointer.xy, highlight, shadow
    float4 gScreen;  // scene size.xy, dpi scale, dark theme (0/1)
    float4 gOrigin;  // surface origin in the scene.xy, surface size.xy
    float4 gRipple;  // centre.xy, age in seconds (<0 = none), strength
};

Texture2D    gScene  : register(t0);   // desktop behind the glass, with mips
SamplerState gLinear : register(s0);   // trilinear, clamp

float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    float2 corner = float2((id & 1) ? 1.0 : -1.0, (id & 2) ? 1.0 : -1.0);
    float2 px = gRect.xy + corner * (gRect.zw + 64.0 * gScreen.z);
    float2 ndc = px / gOrigin.zw * 2.0 - 1.0;
    return float4(ndc.x, -ndc.y, 0.0, 1.0);
}

// Rounded box with a slightly squared-off corner, so curvature eases in.
float Sdf(float2 p)
{
    const float n = 2.35;
    float r = min(gShape.x, min(gRect.z, gRect.w));
    float2 q = abs(p) - gRect.zw + r;
    float2 m = max(q, 0.0001);
    return pow(pow(m.x, n) + pow(m.y, n), 1.0 / n) + min(max(q.x, q.y), 0.0) - r;
}

float2 SdfNormal(float2 p)
{
    const float2 e = float2(0.75, 0.0);
    float2 g = float2(Sdf(p + e.xy) - Sdf(p - e.xy), Sdf(p + e.yx) - Sdf(p - e.yx));
    return g / max(length(g), 0.0001);
}

float SoftShadow(float d, float sigma)
{
    float x = max(d + sigma, 0.0) / (sigma * 2.0);
    return exp(-x * x * 2.2);
}

float3 SampleBlur(float2 px, float radius)
{
    float2 texel = 1.0 / gScreen.xy;
    if (radius < 0.6)
        return gScene.SampleLevel(gLinear, px * texel, 0).rgb;
    // Golden-angle spiral over a mip chosen to match the spacing of the taps.
    float lod = max(log2(radius * 0.55), 0.0);
    float3 sum = 0.0;
    [unroll] for (int i = 0; i < 12; i++)
    {
        float a = i * 2.39996323;
        float2 o = float2(cos(a), sin(a)) * sqrt((i + 0.5) / 12.0) * radius;
        sum += gScene.SampleLevel(gLinear, (px + o) * texel, lod).rgb;
    }
    return sum / 12.0;
}

// Where the ray under this pixel lands, relative to going straight through.
float2 Bend(float3 normal, float ior, float thickness)
{
    float3 r = refract(float3(0.0, 0.0, -1.0), normal, 1.0 / ior);
    return r.xy / max(-r.z, 0.2) * thickness;
}

float4 PSMain(float4 pos : SV_Position) : SV_Target
{
    float s = gScreen.z;
    float2 p = pos.xy - gRect.xy;
    float d = Sdf(p);
    float cover = saturate(0.5 - d);

    float shadow = SoftShadow(Sdf(p - float2(0.0, 9.0 * s)), 20.0 * s) * 0.30
                 + SoftShadow(Sdf(p - float2(0.0, 1.5 * s)), 3.0 * s) * 0.16;
    shadow *= gLight.w * gOptic.w;
    if (cover <= 0.0)
        return float4(0.0, 0.0, 0.0, shadow);

    float2 n = SdfNormal(p);
    float depth = max(-d, 0.0);
    float rim = max(min(gShape.y, min(gRect.z, gRect.w)), 1.0);

    // Convex squircle rim: h(t) = (1 - (1-t)^4)^(1/4)
    float u = 1.0 - saturate(depth / rim);
    float u4 = u * u * u * u;
    float h = pow(max(1.0 - u4, 0.0001), 0.25);
    float slope = min(u * u * u / pow(max(1.0 - u4, 0.0001), 0.75), 5.0);
    float3 normal = normalize(float3(n * slope, 1.0));

    // Click ripple: a decaying ring that tilts the surface as it passes.
    if (gRipple.z >= 0.0)
    {
        float2 rp = pos.xy - gRipple.xy;
        float dist = length(rp);
        float front = gRipple.z * 620.0 * s;
        float band = (dist - front) / (34.0 * s);
        float wave = sin(band * 3.0) * exp(-band * band) * exp(-gRipple.z * 3.2) * gRipple.w;
        normal = normalize(normal + float3(rp / max(dist, 1.0) * wave, 0.0));
    }

    float thickness = rim * (0.55 + h) * gShape.z;
    float2 magnify = -p * gOptic.z;
    float2 base = pos.xy + gOrigin.xy + magnify;
    float2 bend = Bend(normal, 1.50, thickness);
    // Keep the bent rim crisper than the middle, where text sits.
    float blur = gOptic.x * lerp(0.25, 1.0, smoothstep(0.2, 1.1, depth / rim));
    float3 c;
    if (gShape.w > 0.001 && dot(bend, bend) > 0.25)
    {
        // Red bends least and blue most, as in real glass.
        float k = 0.13 * gShape.w;
        c.r = SampleBlur(base + Bend(normal, 1.50 - k, thickness), blur).r;
        c.g = SampleBlur(base + bend, blur).g;
        c.b = SampleBlur(base + Bend(normal, 1.50 + k, thickness), blur).b;
    }
    else
    {
        c = SampleBlur(base + bend, blur);
    }

    // Tint, strengthened where the backdrop would fight the text on top.
    const float3 kLuma = float3(0.2126, 0.7152, 0.0722);
    float local = dot(gScene.SampleLevel(gLinear, (pos.xy + gOrigin.xy) / gScreen.xy, 6.0).rgb, kLuma);
    float clash = gScreen.w > 0.5 ? local : 1.0 - local;
    c = lerp(dot(c, kLuma).xxx, c, gOptic.y);
    float tint = lerp(gTint.a, max(gTint.a, 0.66), smoothstep(0.42, 0.95, clash));
    c = lerp(c, gTint.rgb, tint);

    // Lighting: a key light from the upper left, its bounce opposite, and a
    // softer light that follows the pointer.
    float2 key = normalize(float2(-0.55, -0.84));
    float facing = dot(n, key);
    float2 toPointer = gLight.xy - pos.xy;
    float near = exp(-dot(toPointer, toPointer) / (2.0 * 110.0 * 110.0 * s * s));
    float edge = exp(-depth / (1.15 * s));
    float sheen = u * u * u;
    float lit = pow(saturate(facing), 1.6) + 0.62 * pow(saturate(-facing), 2.4) + 0.16;
    c += gLight.z * (edge * (0.62 * lit + 0.55 * near)
                   + sheen * (0.15 * saturate(facing) + 0.10 * near) + 0.045 * near);
    c *= 1.0 - 0.16 * sheen * saturate(-facing);              // shaded far rim
    c *= 1.0 - 0.10 * (1.0 - gScreen.w) * edge * (1.0 - lit); // definition on white

    // A little noise hides 8-bit banding in the wide blurs.
    c += (frac(sin(dot(pos.xy, float2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;

    float a = cover * gOptic.w;
    return float4(saturate(c) * a, a + shadow * (1.0 - a));
}
