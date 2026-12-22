cbuffer SpineCB : register(b0) {
    float4x4 uViewProj;
};

cbuffer SoftMaskCB : register(b1) {
    float2 uTexelSize;
    float uMaskSoftness;
    float _smPad;
};

cbuffer FadeCB : register(b2) {
    float4 uFadeColor;
};

struct VSInput {
    float2 pos   : POSITION;
    float2 uv    : TEXCOORD0;
    float4 light : COLOR0;
    float4 dark  : COLOR1;
};

struct PSInput {
    float4 pos   : SV_POSITION;
    float2 uv    : TEXCOORD0;
    float4 light : COLOR0;
    float4 dark  : COLOR1;
};

struct FullscreenPSInput {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

Texture2D gTexture : register(t0);
Texture2D gMaskTex : register(t1);
SamplerState gSampler : register(s0);

PSInput VSMain(VSInput input) {
    PSInput output;
    output.pos   = mul(uViewProj, float4(input.pos, 0.0f, 1.0f));
    output.uv    = input.uv;
    output.light = input.light;
    output.dark  = input.dark;
    return output;
}

float4 PSMain(PSInput input) : SV_TARGET {
    float4 texColor = gTexture.Sample(gSampler, input.uv);
    float4 outColor;
    outColor.a = texColor.a * input.light.a;
    outColor.rgb = ((texColor.a - 1.0f) * input.dark.a + 1.0f - texColor.rgb) * input.dark.rgb
                 + texColor.rgb * input.light.rgb;
    return outColor;
}

FullscreenPSInput SoftMaskVSMain(uint vid : SV_VertexID) {
    FullscreenPSInput o;
    float2 pos = float2((vid == 1) ? 3.0f : -1.0f, (vid == 2) ? -3.0f : 1.0f);
    o.pos = float4(pos, 0.0f, 1.0f);
    o.uv  = float2((pos.x + 1.0f) * 0.5f, (1.0f - pos.y) * 0.5f);
    return o;
}

float4 SoftMaskPSMain(FullscreenPSInput input) : SV_TARGET {
    float4 light = gTexture.Sample(gSampler, input.uv);
    float m = gMaskTex.Sample(gSampler, input.uv).a;
    if (uMaskSoftness <= 0.5f) {
        float edge = max(uMaskSoftness, 0.005f);
        m = smoothstep(0.5f - edge, 0.5f + edge, m);
    } else {
        float2 r = (uMaskSoftness - 0.5f) * 4.0f * uTexelSize;
        m = m * 0.4f
          + gMaskTex.Sample(gSampler, input.uv + float2(r.x, 0.0f)).a * 0.15f
          + gMaskTex.Sample(gSampler, input.uv - float2(r.x, 0.0f)).a * 0.15f
          + gMaskTex.Sample(gSampler, input.uv + float2(0.0f, r.y)).a * 0.15f
          + gMaskTex.Sample(gSampler, input.uv - float2(0.0f, r.y)).a * 0.15f;
    }
    return light * m;
}

FullscreenPSInput FadeVSMain(uint vid : SV_VertexID) {
    FullscreenPSInput o;
    float2 pos = float2((vid == 1) ? 3.0f : -1.0f, (vid == 2) ? -3.0f : 1.0f);
    o.pos = float4(pos, 0.0f, 1.0f);
    o.uv  = float2(0.0f, 0.0f);
    return o;
}

float4 FadePSMain(FullscreenPSInput input) : SV_TARGET {
    return uFadeColor;
}
