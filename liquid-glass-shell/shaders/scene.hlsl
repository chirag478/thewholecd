// Builds the picture the glass looks through: the captured desktop, the
// wallpaper, or a generated scene, with the shell's own layers on top.

cbuffer Scene : register(b0)
{
    float4 sDest;    // x, y, w, h of the quad in target pixels
    float4 sTarget;  // target size.xy, time, output rotation (0-3, quarter turns)
    float4 sUv;      // uv offset.xy, uv scale.xy
};

Texture2D    sTex    : register(t0);
SamplerState sLinear : register(s0);

struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };

V2P VSQuad(uint id : SV_VertexID)
{
    V2P o;
    o.uv = float2(id & 1, id >> 1);
    float2 ndc = (sDest.xy + o.uv * sDest.zw) / sTarget.xy * 2.0 - 1.0;
    o.pos = float4(ndc.x, -ndc.y, 0.0, 1.0);
    return o;
}

float4 PSCopy(V2P i) : SV_Target
{
    float2 uv = i.uv;
    // Duplicated frames arrive unrotated on rotated displays.
    if (sTarget.w > 2.5)      uv = float2(1.0 - uv.y, uv.x);
    else if (sTarget.w > 1.5) uv = 1.0 - uv;
    else if (sTarget.w > 0.5) uv = float2(uv.y, 1.0 - uv.x);
    return sTex.Sample(sLinear, sUv.xy + uv * sUv.zw);
}

float4 PSOpaque(V2P i) : SV_Target { return float4(PSCopy(i).rgb, 1.0); }

float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }

// "Dunes": layered ridges under a low sun. Calm, with crisp edges to bend.
float4 PSDunes(V2P i) : SV_Target
{
    float aspect = sTarget.x / sTarget.y, t = sTarget.z;
    float2 p = float2(i.uv.x * aspect, i.uv.y);
    float3 c = lerp(float3(0.10, 0.22, 0.42), float3(0.98, 0.62, 0.42), smoothstep(0.0, 0.62, p.y));
    float2 sun = p - float2(aspect * 0.64, 0.36);
    c = lerp(c, float3(1.0, 0.93, 0.78), smoothstep(0.101, 0.099, length(sun)));
    c += float3(0.5, 0.28, 0.12) * exp(-length(sun) * 4.5);
    [unroll] for (int k = 0; k < 6; k++)
    {
        float f = k / 5.0;
        float y = 0.46 + f * 0.40
                + 0.055 * sin(p.x * (1.7 + f * 1.3) + k * 2.1 + t * 0.03 * (1.0 + f))
                + 0.022 * sin(p.x * (4.3 - f) + k * 4.7);
        float below = smoothstep(0.0, 0.0016, p.y - y);
        float3 hill = lerp(float3(0.80, 0.42, 0.40), float3(0.09, 0.09, 0.22), f);
        hill += 0.16 * (1.0 - f) * exp(-(p.y - y) * 26.0);
        hill -= 0.05 * step(0.5, frac((p.y - y) * (26.0 - f * 10.0))) * (1.0 - f * 0.4);
        c = lerp(c, hill, below);
    }
    return float4(c, 1.0);
}

// "Reel": stands in for a playing video. Everything moves.
float4 PSReel(V2P i) : SV_Target
{
    float aspect = sTarget.x / sTarget.y, t = sTarget.z;
    float2 p = float2((i.uv.x - 0.5) * aspect, i.uv.y - 0.5);
    float3 c = lerp(float3(0.03, 0.10, 0.16), float3(0.02, 0.32, 0.40), i.uv.y);
    float2 w = p + 0.10 * float2(sin(p.y * 5.0 + t), cos(p.x * 4.0 - t * 0.8));
    float bands = sin(w.x * 15.0 + w.y * 9.0 + t * 1.4);
    c = lerp(c, float3(0.98, 0.42, 0.26), smoothstep(0.72, 0.76, bands));
    c = lerp(c, float3(1.00, 0.84, 0.48), smoothstep(0.94, 0.96, bands));
    [unroll] for (int k = 0; k < 7; k++)
    {
        float a = t * (0.25 + 0.05 * k) + k * 1.7;
        float2 o = float2(cos(a) * (0.35 + 0.07 * k), sin(a * 1.3) * 0.36);
        float r = 0.045 + 0.018 * (k % 3);
        float d = length(p - o) - r;
        float3 ball = lerp(float3(0.96, 0.95, 0.90), float3(0.12, 0.62, 0.70), Hash(float2(k, 3.0)));
        ball *= 0.75 + 0.5 * saturate(0.5 - (p.y - o.y) / (r * 2.0));
        c = lerp(c, ball, smoothstep(0.002, 0.0, d));
    }
    return float4(c, 1.0);
}
