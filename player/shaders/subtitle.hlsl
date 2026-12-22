#ifdef __spirv__
#ifdef BA_STAGE_VS
[[vk::binding(0, 1)]]
#else
[[vk::binding(0, 3)]]
#endif
cbuffer SubCB {
#elif defined(BA_DXIL)
#ifdef BA_STAGE_VS
cbuffer SubCB : register(b0, space1) {
#else
cbuffer SubCB : register(b0, space3) {
#endif
#else
cbuffer SubCB : register(b0) {
#endif
    float4 uRect; // left, top, right, bottom in NDC
    float uOpacity;
    float3 uPad;
};

struct VSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

VSOut VSMain(uint id : SV_VertexID) {
    float2 uv = float2((id == 1 || id == 3) ? 1.0 : 0.0, (id >= 2) ? 1.0 : 0.0);
    VSOut o;
    o.pos = float4(lerp(uRect.x, uRect.z, uv.x), lerp(uRect.y, uRect.w, uv.y), 0.0, 1.0);
    o.uv = uv;
    return o;
}

#ifdef __spirv__
[[vk::combinedImageSampler]][[vk::binding(0, 2)]] Texture2D uTex;
[[vk::combinedImageSampler]][[vk::binding(0, 2)]] SamplerState uSamp;
#elif defined(BA_DXIL)
Texture2D uTex : register(t0, space2);
SamplerState uSamp : register(s0, space2);
#else
Texture2D uTex : register(t0);
SamplerState uSamp : register(s0);
#endif

float4 PSMain(VSOut i) : SV_TARGET {
    return uTex.Sample(uSamp, i.uv) * uOpacity;
}
