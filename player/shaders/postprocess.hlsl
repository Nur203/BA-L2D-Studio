#ifdef __spirv__
[[vk::binding(0, 3)]] cbuffer PostProcessCB {
#elif defined(BA_DXIL)
cbuffer PostProcessCB : register(b0, space3) {
#else
cbuffer PostProcessCB : register(b0) {
#endif
    float2 uTexelSize;
    int    uUseLinear;
    int    uUseColorAdj;

    float  uPostExposure;
    float  uContrast;
    float  uSaturation;
    int    uUseLGG;

    float4 uColorFilter; // rgb, pad
    float4 uLift;
    float4 uGamma;
    float4 uGain;

    int    uUseCA;
    float  uCAIntensity;
    int    uUseDOF;
    float  uDOFRadius;

    int    uUsePanini;
    float  uPaniniDistance;
    float  uPaniniCrop;
    float  _pad0;
};

#ifdef __spirv__
[[vk::combinedImageSampler]][[vk::binding(0, 2)]] Texture2D gSceneTex;
[[vk::combinedImageSampler]][[vk::binding(0, 2)]] SamplerState gSampler;
#elif defined(BA_DXIL)
Texture2D gSceneTex : register(t0, space2);
SamplerState gSampler : register(s0, space2);
#else
Texture2D gSceneTex : register(t0);
SamplerState gSampler : register(s0);
#endif

struct PSInput {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

PSInput VSMain(uint vid : SV_VertexID) {
    PSInput o;
    float2 pos = float2((vid == 1) ? 3.0f : -1.0f, (vid == 2) ? -3.0f : 1.0f);
    o.pos = float4(pos, 0.0f, 1.0f);
    o.uv  = float2((pos.x + 1.0f) * 0.5f, (1.0f - pos.y) * 0.5f);
    return o;
}

float3 srgbToLinear(float3 c) {
    c = max(c, 0.0f);
    return lerp(c / 12.92f, pow(max((c + 0.055f) / 1.055f, 1e-6f), 2.4f), step(0.04045f, c));
}

float3 linearToSrgb(float3 c) {
    c = max(c, 0.0f);
    return lerp(c * 12.92f, 1.055f * pow(max(c, 1e-6f), 1.0f / 2.4f) - 0.055f, step(0.0031308f, c));
}

float2 applyPanini(float2 uv) {
    float2 centered = uv * 2.0f - 1.0f;
    float d = uPaniniDistance;
    float s = (d + 1.0f) / (d + cos(centered.x * 0.785398f));
    float2 proj = centered * lerp(1.0f, s, 0.35f);
    if (uPaniniCrop > 0.0f) {
        float edgeScale = lerp(1.0f, (d + 1.0f) / (d + 0.707106f), 0.35f * uPaniniCrop);
        proj /= edgeScale;
    }
    return proj * 0.5f + 0.5f;
}

float4 sampleScene(float2 uv) {
    return gSceneTex.Sample(gSampler, saturate(uv));
}

float4 applyDOF(float2 uv) {
    float4 center = sampleScene(uv);
    if (uUseDOF == 0 || uDOFRadius <= 0.0001f) {
        return center;
    }
    float2 stepUv = uTexelSize * uDOFRadius;
    float4 acc = center * 4.0f;
    acc += (sampleScene(uv + float2(stepUv.x, 0.0f)) + sampleScene(uv - float2(stepUv.x, 0.0f))) * 2.0f;
    acc += (sampleScene(uv + float2(0.0f, stepUv.y)) + sampleScene(uv - float2(0.0f, stepUv.y))) * 2.0f;
    acc += sampleScene(uv + float2(stepUv.x, stepUv.y));
    acc += sampleScene(uv - float2(stepUv.x, stepUv.y));
    acc += sampleScene(uv + float2(stepUv.x, -stepUv.y));
    acc += sampleScene(uv - float2(stepUv.x, -stepUv.y));
    return acc / 16.0f;
}

float3 applyUnityLGG(float3 col) {
    float3 liftVec  = (uLift.rgb - 1.0f) + uLift.www;
    float3 gainVec  = max(uGain.rgb + uGain.www, 0.0f);
    float3 gammaVec = max(uGamma.rgb + uGamma.www, 0.01f);

    col = col * gainVec + liftVec;
    col = max(col, 0.0f);
    if (any(abs(gammaVec - 1.0f) > 0.0005f)) {
        col = pow(max(col, 1e-6f), 1.0f / gammaVec);
    }
    return col;
}

float4 PSMain(PSInput input) : SV_TARGET {
    float2 uv = input.uv;

    if (uUsePanini == 1) {
        uv = saturate(applyPanini(uv));
    }

    float4 texel;
    if (uUseCA == 1 && uCAIntensity > 0.0001f) {
        float2 coords = uv * 2.0f - 1.0f;
        float2 dir = coords * dot(coords, coords) * uCAIntensity * 0.012f;
        float4 gb = applyDOF(uv);
        float r = sampleScene(uv - dir).r;
        float b = sampleScene(uv + dir).b;
        texel = float4(r, gb.g, b, gb.a);
    } else {
        texel = applyDOF(uv);
    }

    float3 rgb = texel.rgb;
    if (uUseLinear == 1) {
        rgb = srgbToLinear(rgb);
    }

    if (uUseColorAdj == 1) {
        rgb *= exp2(uPostExposure);
        rgb *= uColorFilter.rgb;
        float c = (uContrast / 100.0f) + 1.0f;
        float mid = (uUseLinear == 1) ? 0.21763764f : 0.5f;
        rgb = (rgb - mid) * c + mid;
        float luma = dot(rgb, float3(0.2126f, 0.7152f, 0.0722f));
        float sat = (uSaturation / 100.0f) + 1.0f;
        rgb = lerp(luma.xxx, rgb, sat);
    }

    if (uUseLGG == 1) {
        rgb = applyUnityLGG(rgb);
    }

    if (uUseLinear == 1) {
        rgb = linearToSrgb(rgb);
    }

    // Interleaved Gradient Noise dithering to eliminate 8-bit banding
    float ign = frac(52.9829189f * frac(dot(input.pos.xy, float2(0.06711056f, 0.00583715f))));
    rgb += (ign - 0.5f) * (1.5f / 255.0f);

    return float4(saturate(rgb), texel.a);
}
