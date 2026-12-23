#pragma once

#include "core/CharacterConfig.h"
#include "spine/CameraMaskLag.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace ba {

class VfxLayersCore {
public:
    static constexpr int kMaskW = 160;
    static constexpr int kMaskH = 90;
    static constexpr size_t kPhaseCount = 3;
    static constexpr size_t kLayerCount = 2; // 0: large, 1: small
    static constexpr size_t kMaxQuads = 512;
    static constexpr size_t kMaxVerts = kMaxQuads * 6;

    struct ManualPoint {
        float x = 0.0f;
        float y = 0.0f;
    };

    struct BokehPhaseCfg {
        bool enabled = true;
        int count = 0;
        float minRadius = 120.0f;
        float maxRadius = 180.0f;
        float minSpacingRatio = 0.55f;
        float opacity = 1.0f;
        float edgeSoftness = 1.0f;
        float randomness = 1.0f;
        float duration = 6.0f;
        float ringCenter = 0.22f;
        float ringFalloff = 1.0f;
        float minDepth = 0.25f;
        float maxDepth = 0.55f;
        bool isGradient = true;
        float sizeScale = 1.0f;
        float opacityScale = 1.0f;
    };

    struct GlitterPhaseCfg {
        bool enabled = true;
        int count = 0;
        float minSize = 1.5f;
        float maxSize = 4.2f;
        float opacity = 0.72f;
        float speed = 0.008f;
        float twinkleSpeed = 2.2f;
    };

    struct DebugBokehCircle {
        int layerIdx = 0;
        int slotIndex = 0;
        bool isManual = false;
        float screenX = 0.0f;
        float screenY = 0.0f;
        float radiusPx = 0.0f;
        float spacingRatio = 0.55f;
    };

    struct VfxVertex {
        float x, y;
        float u, v;
        float r, g, b, a;
        float softness, gradient, ringCenter, ringFalloff;
    };
    static_assert(sizeof(VfxVertex) == 48, "VfxVertex must be 48 bytes");

    void resize(float vpW, float vpH);

    void loadForCharacter(const CharacterConfig& cfg, float vpW, float vpH);
    void resetTimeline();
    void onIntroCut(int cutIndex, bool hasSeed, int cutSeed);

    void update(float dt, bool paused, float elapsedTime);

    void buildFrameQuads(float vpW, float vpH, float fadeOutAmount,
                         const MaskLagOffset& maskLag, float l2dScale,
                         std::vector<VfxVertex>& outBokehVerts,
                         std::vector<VfxVertex>& outGlitterVerts);

    bool enableBokeh = true;
    float userBokehOpacity = 1.0f;
    bool enableGlitter = true;
    float userGlitterOpacity = 1.0f;

    // DevTools debug controls (inactive by default; zero impact on runtime/wallpaper/tests)
    int bokehPhaseLock = -1;
    int glitterPhaseLock = -1;
    bool bokehFreeze = false;
    bool glitterFreeze = false;
    float debugViewScale = 1.0f;

    bool hasBokeh() const { return m_bokehCfgEnabled; }
    bool hasGlitter() const { return m_glitterCfgEnabled; }
    int livePhase(bool isBokeh) const {
        const float zStart = isBokeh ? m_bokehZoomStart : m_glitterZoomStart;
        const float zEnd = isBokeh ? m_bokehZoomEnd : m_glitterZoomEnd;
        if (m_elapsedTime >= zEnd) return 2;
        if (m_elapsedTime >= zStart) return 1;
        return 0;
    }

    // Mask editing & atomic PNG export (160x90)
    size_t paintMaskCircle(bool isBokeh, int phaseIdx, float normX, float normY, float brushRadiusGrid, bool erase);
    void copyMaskToAllPhases(bool isBokeh, int srcPhaseIdx);
    void resetMaskToDefault(bool isBokeh, int phaseIdx);
    void clearMask(bool isBokeh, int phaseIdx);
    const std::array<uint8_t, kMaskW * kMaskH>& maskGrid(bool isBokeh, int phaseIdx) const;
    bool saveMaskPng(bool isBokeh, int phaseIdx, const std::filesystem::path& charDir, std::string& outErr) const;

    // Bokeh editing
    BokehPhaseCfg& bokehPhaseCfg(int layerIdx, int phaseIdx);
    const BokehPhaseCfg& bokehPhaseCfg(int layerIdx, int phaseIdx) const;
    void resetBokehSpacing(int layerIdx, int phaseIdx);
    void resetBokehPhaseScales(int phaseIdx);
    float bokehCrossLayerMinDist() const { return m_bokehCrossLayerMinDist; }
    void setBokehCrossLayerMinDist(float v);
    void setBokehSeed(uint32_t s);
    void rebuildBokehPools();
    float bokehZoomStart() const { return m_bokehZoomStart; }
    float bokehZoomEnd() const { return m_bokehZoomEnd; }
    float bokehRingCenter() const { return m_bokehCfgs[0][0].ringCenter; }
    float bokehRingFalloff() const { return m_bokehCfgs[0][0].ringFalloff; }
    void setBokehCfgEnabled(bool en) { m_bokehCfgEnabled = en; }
    std::array<float, 3> bokehColor() const { return m_bokehColor; }
    void setBokehColor(const std::array<float, 3>& c) { m_bokehColor = c; }
    float bokehGlobalOpacity() const { return m_bokehGlobalOpacity; }
    void setBokehGlobalOpacity(float v) { m_bokehGlobalOpacity = std::clamp(v, 0.0f, 1.0f); }
    const std::vector<ManualPoint>& bokehManualPoints(int layerIdx, int phaseIdx) const;
    size_t bokehManualCountForPhase(int phaseIdx) const;
    void screenToBokehManualNorm(int layerIdx, int phaseIdx, float screenX, float screenY,
                                 float vpW, float vpH, const MaskLagOffset& maskLag, float l2dScale,
                                 float& outNormX, float& outNormY) const;
    void addBokehManualPoint(int layerIdx, int phaseIdx, float normX, float normY);
    bool deleteNearestBokehManualPoint(int layerIdx, int phaseIdx, float screenX, float screenY,
                                       float vpW, float vpH, const MaskLagOffset& maskLag, float l2dScale,
                                       float maxDistPx = 28.0f);
    void clearBokehManualPoints(int phaseIdx);
    void getBokehClearanceCircles(int phaseIdx, float vpW, float vpH, const MaskLagOffset& maskLag,
                                  float l2dScale, std::vector<DebugBokehCircle>& out) const;

    // Glitter editing
    GlitterPhaseCfg& glitterPhaseCfg(int phaseIdx);
    const GlitterPhaseCfg& glitterPhaseCfg(int phaseIdx) const;
    void resetGlitterPhase(int phaseIdx);
    void setGlitterSeed(uint32_t s);
    void rebuildGlitterPools();
    float glitterZoomStart() const { return m_glitterZoomStart; }
    float glitterZoomEnd() const { return m_glitterZoomEnd; }
    void setGlitterCfgEnabled(bool en) { m_glitterCfgEnabled = en; }
    std::array<float, 3> glitterColor() const { return m_glitterColor; }
    void setGlitterColor(const std::array<float, 3>& c) { m_glitterColor = c; }

    float elapsedTime() const { return m_elapsedTime; }

    uint32_t lastBokehQuads() const { return m_lastBokehQuads; }
    uint32_t lastGlitterQuads() const { return m_lastGlitterQuads; }
    std::array<size_t, 3> bokehMaskValidCounts() const {
        return {m_bokehMasks[0].points.size(), m_bokehMasks[1].points.size(), m_bokehMasks[2].points.size()};
    }
    std::array<size_t, 3> glitterMaskValidCounts() const {
        return {m_glitterMasks[0].points.size(), m_glitterMasks[1].points.size(), m_glitterMasks[2].points.size()};
    }
    size_t bokehManualCount() const { return m_bokehManualTotal; }
    uint32_t bokehSeed() const { return m_bokehSeed; }
    uint32_t glitterSeed() const { return m_glitterSeed; }
    std::array<float, 3> bokehWeights() const { return m_bokehWeights; }
    std::array<float, 3> glitterWeights() const { return m_glitterWeights; }
    int introCutSeedOffset() const { return m_introCutSeedOffset; }

protected:
    void clearSimulationState();

    uint32_t m_lastBokehQuads = 0;
    uint32_t m_lastGlitterQuads = 0;

private:
    struct MaskGrid {
        std::array<uint8_t, kMaskW * kMaskH> grid{};
        std::vector<std::array<float, 2>> points;

        void clear();
        void extractFromRgba(const uint8_t* rgba, int srcW, int srcH);
        void fillBokehDefaultCorners(int phaseIdx);
        void fillFull();
        bool isAllowed(float normX, float normY) const;
        bool isCircleStrictlyInside(float cx, float cy, float rPx, float screenW, float screenH) const;
    };

    struct BokehParticle {
        int slotIndex = 0;
        int cycle = 0;
        bool isManual = false;
        bool hidden = true;
        float normX = -1.0f;
        float normY = -1.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        float depth = 0.5f;
        float radius = 120.0f;
        float targetRadius = 120.0f;
        float alphaFactor = 1.0f;
        float life = 0.0f;
        float duration = 6.0f;
    };

    struct GlitterParticle {
        int slotIndex = 0;
        int respawnSeq = 0;
        bool hidden = true;
        float x = -1.0f;
        float y = -1.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        float size = 2.0f;
        float phaseOffset = 0.0f;
        float twinkleFreq = 2.0f;
        float peakAlpha = 0.7f;
    };

    struct ProjectedCircle {
        float fx = 0.5f;
        float fy = 0.5f;
        float r = 100.0f;
    };

    float refScale() const;
    ProjectedCircle projectBokehCircle(float normX, float normY, float radius, float depth,
                                       int phaseIdx, float l2dScale) const;
    float findBestFittingRadius(int phaseIdx, float normX, float normY, float targetR,
                                float minAllowedR, float depth, float screenW, float screenH,
                                float l2dScale) const;

    void loadBokehConfig(const CharacterConfig& cfg);
    void loadGlitterConfig(const CharacterConfig& cfg);
    void loadMaskForPhase(MaskGrid& out, bool isBokeh, const std::filesystem::path& charDir,
                          const std::string& sid, const std::string& sourceUrl, int phaseIdx,
                          std::unordered_map<std::string, std::filesystem::path>& dirCache);

    void rebuildAllBokehPools();
    void syncBokehPool(int layerIdx, int phaseIdx);
    void randomizeSingleBokeh(BokehParticle& p, const BokehPhaseCfg& cfg, bool isInitial,
                              int phaseIdx, int layerIdx);
    void initManualBokeh(BokehParticle& p, const ManualPoint& pt, const BokehPhaseCfg& cfg,
                         int idx, int usedManualCount, int phaseIdx, int layerIdx, bool preserveLife);

    void rebuildAllGlitterPools();
    void syncGlitterPool(int phaseIdx);
    GlitterParticle createGlitterParticle(int slotIndex, int phaseIdx, const GlitterPhaseCfg& cfg,
                                          bool initial, int respawnSeq) const;
    bool sampleGlitterPoint(int phaseIdx, uint32_t seedVal, float& outX, float& outY) const;

    void pushQuad(std::vector<VfxVertex>& verts, float cx, float cy, float radius,
                  float vpW, float vpH, float r, float g, float b, float a,
                  float softness, float gradient, float ringCenter, float ringFalloff);

    float m_vpW = 1280.0f;
    float m_vpH = 720.0f;
    float m_lastDt = 0.0f;
    float m_elapsedTime = 0.0f;
    float m_l2dScale = 0.8f;
    int m_introCutSeedOffset = 0;

    // Bokeh state
    bool m_bokehCfgEnabled = false;
    uint32_t m_bokehSeed = 2026u;
    float m_bokehZoomStart = 4.5f;
    float m_bokehZoomEnd = 15.5f;
    float m_bokehGlobalOpacity = 1.0f;
    float m_bokehCrossLayerMinDist = 0.75f;
    bool m_maskCheckCenterOnly = true;
    std::array<float, 3> m_bokehColor = {248.0f / 255.0f, 244.0f / 255.0f, 238.0f / 255.0f};
    std::array<float, 3> m_bokehWeights = {1.0f, 0.0f, 0.0f};
    MaskGrid m_bokehMasks[kPhaseCount];
    BokehPhaseCfg m_bokehCfgs[kLayerCount][kPhaseCount];
    BokehPhaseCfg m_bokehDefaultCfgs[kLayerCount][kPhaseCount];
    std::vector<ManualPoint> m_manualPoints[kLayerCount][kPhaseCount];
    size_t m_bokehManualTotal = 0;
    std::vector<BokehParticle> m_bokehPools[kLayerCount][kPhaseCount];

    // Glitter state
    bool m_glitterCfgEnabled = false;
    uint32_t m_glitterSeed = 4049u;
    float m_glitterZoomStart = 4.5f;
    float m_glitterZoomEnd = 15.5f;
    std::array<float, 3> m_glitterColor = {1.0f, 248.0f / 255.0f, 232.0f / 255.0f};
    std::array<float, 3> m_glitterWeights = {1.0f, 0.0f, 0.0f};
    MaskGrid m_glitterMasks[kPhaseCount];
    GlitterPhaseCfg m_glitterCfgs[kPhaseCount];
    GlitterPhaseCfg m_glitterDefaultCfgs[kPhaseCount];
    std::vector<GlitterParticle> m_glitterPools[kPhaseCount];
};

} // namespace ba
