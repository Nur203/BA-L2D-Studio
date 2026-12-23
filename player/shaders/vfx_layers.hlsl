struct VSInput {
#ifdef BA_DXIL
    float2 pos    : TEXCOORD0;
    float2 uv     : TEXCOORD1;
    float4 color  : TEXCOORD2;
    float4 params : TEXCOORD3; // x: softness, y: gradient, z: ringCenter, w: ringFalloff
#else
    float2 pos    : POSITION;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
    float4 params : TEXCOORD1; // x: softness, y: gradient, z: ringCenter, w: ringFalloff
#endif
};

struct PSInput {
    float4 pos    : SV_POSITION;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
    float4 params : TEXCOORD1;
};

PSInput VSMain(VSInput input) {
    PSInput o;
    o.pos = float4(input.pos, 0.0f, 1.0f);
    o.uv = input.uv;
    o.color = input.color;
    o.params = input.params;
    return o;
}

float4 PSBokeh(PSInput input) : SV_TARGET {
    float dist = length(input.uv);
    if (dist > 1.0f) discard;
    float softness = input.params.x;
    float gradient = input.params.y;
    float ringCenter = input.params.z;
    float ringFalloff = input.params.w;

    float solidEdge = clamp(1.0f - softness, 0.05f, 0.999f);
    float outerMask = 1.0f - smoothstep(solidEdge, 1.0f, dist);
    float t = smoothstep(0.0f, solidEdge, dist);
    float ringWeight = lerp(saturate(ringCenter), 1.0f, pow(max(t, 1e-6f), max(0.01f, ringFalloff)));
    float shapeFactor = lerp(1.0f, ringWeight, saturate(gradient));
    float outAlpha = input.color.a * outerMask * shapeFactor;
    return float4(input.color.rgb * outAlpha, outAlpha);
}

float4 PSGlitter(PSInput input) : SV_TARGET {
    float d = length(input.uv);
    if (d > 1.0f) discard;
    float invD = max(1e-6f, 1.0f - d);
    float core = pow(invD, 2.4f);
    float halo = pow(invD, 1.1f) * 0.45f;
    float alpha = saturate(core + halo) * input.color.a;
    return float4(input.color.rgb * alpha, alpha);
}
