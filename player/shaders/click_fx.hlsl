// Adapted from CialloKing/ba-click-fx-desktop (GPL-2.0)
// Source: src/windows/src/embedded_fx_shaders.hpp
// Only material + Unity Bloom passes are retained; overlay/WGC/DComp/Spout2 omitted.
// FinalPremulCompositePixel keeps saturated premultiplied-alpha BA cyan core (ONE, INV_SRC_ALPHA)
// with soft HDR shoulder and sRGB gamma-encoded bloom transport alpha matching ba-click-fx.js.

#ifdef __spirv__
[[vk::binding(0, 1)]] cbuffer ViewportConstants {
    float2 ViewportSize;
    float2 ViewportPadding;
};

[[vk::binding(0, 3)]] cbuffer BloomConstants {
    float2 SourceTexelSize;
    float  SampleScale;
    float  ExposureGain;

    float  Threshold;
    float  Knee;
    float  ClampValue;
    float  BloomEnabled;
};

[[vk::combinedImageSampler]][[vk::binding(0, 2)]] Texture2D<float4> MaterialTexture;
[[vk::combinedImageSampler]][[vk::binding(0, 2)]] SamplerState MaterialSampler;

[[vk::combinedImageSampler]][[vk::binding(0, 2)]] Texture2D<float4> Source0;
[[vk::combinedImageSampler]][[vk::binding(0, 2)]] SamplerState LinearClampSampler;
[[vk::combinedImageSampler]][[vk::binding(1, 2)]] Texture2D<float4> Source1;
[[vk::combinedImageSampler]][[vk::binding(1, 2)]] SamplerState Source1Sampler;
#define BA_SOURCE1_SAMPLER Source1Sampler
#elif defined(BA_DXIL)
cbuffer ViewportConstants : register(b0, space1) {
    float2 ViewportSize;
    float2 ViewportPadding;
};

cbuffer BloomConstants : register(b0, space3) {
    float2 SourceTexelSize;
    float  SampleScale;
    float  ExposureGain;

    float  Threshold;
    float  Knee;
    float  ClampValue;
    float  BloomEnabled;
};

Texture2D<float4> MaterialTexture : register(t0, space2);
SamplerState MaterialSampler : register(s0, space2);

Texture2D<float4> Source0 : register(t0, space2);
SamplerState LinearClampSampler : register(s0, space2);
Texture2D<float4> Source1 : register(t1, space2);
SamplerState Source1Sampler : register(s1, space2);
#define BA_SOURCE1_SAMPLER Source1Sampler
#else
cbuffer ViewportConstants : register(b0) {
    float2 ViewportSize;
    float2 ViewportPadding;
};

cbuffer BloomConstants : register(b1) {
    float2 SourceTexelSize;
    float  SampleScale;
    float  ExposureGain;

    float  Threshold;
    float  Knee;
    float  ClampValue;
    float  BloomEnabled;
};

Texture2D<float4> MaterialTexture : register(t0);
SamplerState MaterialSampler : register(s0);

Texture2D<float4> Source0 : register(t0);
Texture2D<float4> Source1 : register(t1);
SamplerState LinearClampSampler : register(s0);
#define BA_SOURCE1_SAMPLER LinearClampSampler
#endif

struct VertexInput {
#ifdef BA_DXIL
    float2 positionPixels    : TEXCOORD0;
    float2 uv                : TEXCOORD1;
    float4 color             : TEXCOORD2;
    float  intensity         : TEXCOORD3;
    float  dissolveThreshold : TEXCOORD4;
    float  bloomEnabled      : TEXCOORD5;
    float  coverageFactor    : TEXCOORD6;
    float  globalOpacity     : TEXCOORD7;
#else
    float2 positionPixels    : POSITION;
    float2 uv                : TEXCOORD0;
    float4 color             : COLOR0;
    float  intensity         : TEXCOORD1;
    float  dissolveThreshold : TEXCOORD2;
    float  bloomEnabled      : TEXCOORD3;
    float  coverageFactor    : TEXCOORD4;
    float  globalOpacity     : TEXCOORD5;
#endif
};

struct PixelInput {
    float4 position          : SV_POSITION;
    float2 uv                : TEXCOORD0;
    float4 color             : COLOR0;
    float  intensity         : TEXCOORD1;
    float  dissolveThreshold : TEXCOORD2;
    float  bloomEnabled      : TEXCOORD3;
    float  coverageFactor    : TEXCOORD4;
    float  globalOpacity     : TEXCOORD5;
};

PixelInput SpriteVertex(VertexInput input) {
    PixelInput output;
    const float2 normalized = input.positionPixels / max(ViewportSize, float2(1.0, 1.0));
    output.position = float4(
        normalized.x * 2.0 - 1.0,
        1.0 - normalized.y * 2.0,
        0.0,
        1.0);
    output.uv = input.uv;
    output.color = input.color;
    output.intensity = input.intensity;
    output.dissolveThreshold = input.dissolveThreshold;
    output.bloomEnabled = input.bloomEnabled;
    output.coverageFactor = input.coverageFactor;
    output.globalOpacity = input.globalOpacity;
    return output;
}

float4 CrossPixel(PixelInput input) : SV_Target0 {
    const float4 sampleValue = MaterialTexture.Sample(MaterialSampler, input.uv);
    // m_texCircle is R8G8B8A8_UNORM_SRGB (already linear); avoid squaring by shape so the
    // center disk retains bright electric sky-cyan energy matching WebGL ClickFX.
    const float shape = sampleValue.r;
    const float perceptualShape = sqrt(saturate(shape));
    const float globalOpacity = saturate(input.globalOpacity);
    const float3 emission = sampleValue.rgb
        * input.color.rgb
        * input.intensity
        * globalOpacity;
    const float coverage = saturate(perceptualShape * input.color.a) * globalOpacity;
    return float4(emission, coverage);
}

float4 DissolvePixel(PixelInput input) : SV_Target0 {
    const float4 sampleValue = MaterialTexture.Sample(MaterialSampler, input.uv);
    const float materialCoverage = sampleValue.a * input.color.a;
    // Analytical fwidth smoothstep edge AA replacing hard binary clip() for smooth ring edges.
    const float dissolveDelta = materialCoverage - input.dissolveThreshold;
    const float dissolveWidth = max(fwidth(dissolveDelta) * 0.75, 0.002);
    const float dissolveEdge = smoothstep(-dissolveWidth, dissolveWidth, dissolveDelta);
    if (dissolveEdge <= 0.0001) discard;
    const float globalOpacity = saturate(input.globalOpacity);
    const float coverage = materialCoverage * dissolveEdge * globalOpacity;
    const float3 emission = sampleValue.rgb
        * input.color.rgb
        * input.intensity
        * materialCoverage
        * dissolveEdge
        * globalOpacity;
    return float4(emission, coverage);
}

float4 AdditivePixel(PixelInput input) : SV_Target0 {
    const float4 sampleValue = MaterialTexture.Sample(MaterialSampler, input.uv);
    const float materialCoverage = sampleValue.a * input.color.a;
    const float globalOpacity = saturate(input.globalOpacity);
    const float coverage = materialCoverage * globalOpacity;
    const float3 emission = sampleValue.rgb
        * input.color.rgb
        * input.intensity
        * materialCoverage
        * globalOpacity;
    return float4(emission, coverage);
}

float4 TrailPixel(PixelInput input) : SV_Target0 {
    const float4 sampleValue = MaterialTexture.Sample(MaterialSampler, input.uv);
    const float particleOpacity = saturate(input.color.a);
    const float edgeDistance = min(input.uv.y, 1.0 - input.uv.y);
    const float footprint = max(fwidth(input.uv.y) * 0.5, 0.000001);
    const float geometryCoverage = smoothstep(0.0, footprint, edgeDistance);
    const float materialCoverage = saturate(
        sampleValue.a
        * particleOpacity
        * saturate(input.coverageFactor)
        * geometryCoverage);
    const float globalOpacity = saturate(input.globalOpacity);
    const float coverage = materialCoverage * globalOpacity;
    const float3 emission = sampleValue.rgb
        * input.color.rgb
        * input.intensity
        * particleOpacity
        * globalOpacity;
    return float4(emission, coverage);
}

struct FullscreenOutput {
    float4 position : SV_POSITION;
    float2 uv       : TEXCOORD0;
};

FullscreenOutput FullscreenVertex(uint vertexId : SV_VertexID) {
    FullscreenOutput output;
    output.uv = float2((vertexId << 1U) & 2U, vertexId & 2U);
    output.position = float4(
        output.uv.x * 2.0 - 1.0,
        1.0 - output.uv.y * 2.0,
        0.0,
        1.0);
    return output;
}

float4 FourTap(Texture2D<float4> source, SamplerState samp, float2 uv, float2 offset) {
    return 0.25 * (
        source.Sample(samp, uv + offset * float2(-1.0, -1.0)) +
        source.Sample(samp, uv + offset * float2( 1.0, -1.0)) +
        source.Sample(samp, uv + offset * float2(-1.0,  1.0)) +
        source.Sample(samp, uv + offset * float2( 1.0,  1.0)));
}

float4 BrightPass(float3 source) {
    float3 color = min(max(source, 0.0), ClampValue);
    const float brightness = max(color.r, max(color.g, color.b));
    float soft = clamp(brightness - (Threshold - Knee), 0.0, 2.0 * Knee);
    soft = soft * soft * (0.25 / max(Knee, 0.000001));
    const float contribution = max(soft, brightness - Threshold) / max(brightness, 0.0001);
    return float4(color * contribution, brightness * contribution);
}

float4 PrefilterPixel(FullscreenOutput input) : SV_Target0 {
    const float4 source = FourTap(Source0, LinearClampSampler, input.uv, SourceTexelSize);
    return BrightPass(source.rgb);
}

float4 DownsamplePixel(FullscreenOutput input) : SV_Target0 {
    return FourTap(Source0, LinearClampSampler, input.uv, SourceTexelSize);
}

float4 UpsamplePixel(FullscreenOutput input) : SV_Target0 {
    const float2 offset = SourceTexelSize * (SampleScale * 0.5);
    const float4 coarse = FourTap(Source0, LinearClampSampler, input.uv, offset);
    const float4 currentFine = Source1.Sample(BA_SOURCE1_SAMPLER, input.uv);
    return coarse + currentFine;
}

float LinearToSrgbChannel(float value) {
    const float clamped = saturate(value);
    if (clamped <= 0.0031308) return clamped * 12.92;
    return 1.055 * pow(clamped, 1.0 / 2.4) - 0.055;
}

float3 LinearToSrgb(float3 value) {
    return float3(
        LinearToSrgbChannel(value.r),
        LinearToSrgbChannel(value.g),
        LinearToSrgbChannel(value.b));
}

float3 ToneMapClickFxLinear(float3 hdrLinear) {
    const float3 c = max(hdrLinear, 0.0);
    const float maxC = max(c.r, max(c.g, c.b));
    if (maxC <= 1.0) return c;
    // Soft chromatic shoulder: keeps white flash at (1,1,1), gives luminous neon BA cyan
    // on 5.99x rings/shards and 23.97x trail without clipping trail to flat white.
    const float scaledPeak = 1.0 + 0.42 * log(1.0 + (maxC - 1.0));
    return c * (scaledPeak / maxC);
}

float4 FinalPremulCompositePixel(FullscreenOutput input) : SV_Target0 {
    const float4 direct = Source0.Sample(LinearClampSampler, input.uv);
    float4 bloom = float4(0.0, 0.0, 0.0, 0.0);
    if (BloomEnabled > 0.5) {
        const float2 offset = SourceTexelSize * (SampleScale * 0.5);
        bloom = max(FourTap(Source1, BA_SOURCE1_SAMPLER, input.uv, offset), 0.0);
    }

    const float gain = max(ExposureGain, 0.0);
    const float3 directLinear = max(direct.rgb, 0.0) * 1.22;
    const float3 bloomLinear = bloom.rgb * gain;
    const float3 combinedSrgb = LinearToSrgb(ToneMapClickFxLinear(directLinear + bloomLinear));

    const float sceneCoverage = saturate(direct.a);
    // sRGB gamma-encoded bloom transport alpha matches ba-click-fx.js WebGL2 1:1
    // so soft outer bloom halos stay wide and luminous instead of crushed linearly.
    const float bloomAlpha = saturate(LinearToSrgbChannel(bloom.a * gain) * 1.10);
    const float alpha = saturate(sceneCoverage + bloomAlpha * (1.0 - sceneCoverage));
    if (alpha <= 0.00001) return float4(0.0, 0.0, 0.0, 0.0);

    const float maxSrgb = max(combinedSrgb.r, max(combinedSrgb.g, combinedSrgb.b));
    const float capacityScale = min(1.0, alpha / max(maxSrgb, 0.000001));
    return float4(combinedSrgb * capacityScale, alpha);
}
