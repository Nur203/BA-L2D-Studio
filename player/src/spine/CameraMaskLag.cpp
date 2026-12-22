#include "spine/CameraMaskLag.h"

#include <spine/spine.h>

#include <algorithm>
#include <cctype>
#include <cmath>

namespace ba {

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool containsInsensitive(const char* haystack, const char* needleLower) {
    if (!haystack || !needleLower) return false;
    return toLowerAscii(haystack).find(needleLower) != std::string::npos;
}

spine::Bone* resolveCameraBone(spine::Skeleton* skeleton, const CharacterConfig& cfg) {
    if (!skeleton) return nullptr;
    if (!cfg.cameraBone.empty()) {
        if (spine::Bone* explicitBone = findBoneCaseInsensitive(skeleton, cfg.cameraBone)) {
            return explicitBone;
        }
    }
    auto& bones = skeleton->getData()->getBones();
    for (size_t i = 0; i < bones.size(); ++i) {
        const char* name = bones[i]->getName().buffer();
        if (containsInsensitive(name, "camera")) {
            return skeleton->findBone(bones[i]->getName());
        }
    }
    return nullptr;
}

spine::Bone* resolvePanBone(spine::Skeleton* skeleton, spine::Bone* camBone, const CharacterConfig& cfg) {
    if (!skeleton) return camBone;
    if (!cfg.panBone.empty()) {
        if (spine::Bone* explicitBone = findBoneCaseInsensitive(skeleton, cfg.panBone)) {
            return explicitBone;
        }
    }
    for (const char* name : {"01_All_Layer", "All_Layer"}) {
        if (spine::Bone* found = skeleton->findBone(name)) return found;
    }
    if (camBone) return camBone;
    auto& bones = skeleton->getBones();
    for (size_t i = 0; i < bones.size(); ++i) {
        const char* name = bones[i]->getData().getName().buffer();
        if (containsInsensitive(name, "all_layer") || containsInsensitive(name, "camera")) {
            return bones[i];
        }
    }
    return nullptr;
}

} // namespace

spine::Bone* findBoneCaseInsensitive(spine::Skeleton* skeleton, const std::string& boneName) {
    if (!skeleton || boneName.empty()) return nullptr;
    if (spine::Bone* exact = skeleton->findBone(boneName.c_str())) return exact;
    const std::string lower = toLowerAscii(boneName);
    auto& bones = skeleton->getData()->getBones();
    for (size_t i = 0; i < bones.size(); ++i) {
        const char* name = bones[i]->getName().buffer();
        if (name && toLowerAscii(name) == lower) {
            return skeleton->findBone(bones[i]->getName());
        }
    }
    return nullptr;
}

bool matchSlotPattern(const std::string& slotName, const std::string& pattern) {
    if (pattern.empty()) return false;
    if (pattern.find('*') == std::string::npos) return slotName == pattern;

    const std::string s = toLowerAscii(slotName);
    const std::string p = toLowerAscii(pattern);
    size_t si = 0, pi = 0, starIdx = std::string::npos, matchIdx = 0;
    while (si < s.size()) {
        if (pi < p.size() && p[pi] == s[si]) {
            ++si;
            ++pi;
        } else if (pi < p.size() && p[pi] == '*') {
            starIdx = pi++;
            matchIdx = si;
        } else if (starIdx != std::string::npos) {
            pi = starIdx + 1;
            si = ++matchIdx;
        } else {
            return false;
        }
    }
    while (pi < p.size() && p[pi] == '*') ++pi;
    return pi == p.size();
}

void CameraMaskLag::reset() {
    m_initialized = false;
    m_skeletonRef = nullptr;
    m_camBone = nullptr;
    m_panBone = nullptr;
    m_cameraBoneName.clear();
    m_panBoneName.clear();
    m_anchorPanX = 0.0f;
    m_anchorPanY = 0.0f;
    m_anchorScaleX = 1.0f;
    m_anchorScaleY = 1.0f;
    m_prevPanX = 0.0f;
    m_prevPanY = 0.0f;
    m_prevScaleX = 1.0f;
    m_prevScaleY = 1.0f;
    m_cutSettleFrames = 0;
    m_offset = {0.0f, 0.0f, 1.0f};
}

void CameraMaskLag::update(spine::Skeleton* skeleton,
                           const std::string& track0AnimName,
                           bool hasStartedIdle,
                           const CharacterConfig& cfg,
                           float baseL2dScale,
                           float canvasW,
                           float canvasH,
                           float elapsedTime) {
    if (!skeleton) return;

    if (m_skeletonRef != skeleton) {
        m_skeletonRef = skeleton;
        m_camBone = resolveCameraBone(skeleton, cfg);
        m_panBone = resolvePanBone(skeleton, m_camBone, cfg);
    }

    if (!m_panBone) {
        m_offset = {0.0f, 0.0f, 1.0f};
        return;
    }

    spine::Bone* scaleBone = m_camBone ? m_camBone : m_panBone;
    const char* rawCamName = scaleBone->getData().getName().buffer();
    const char* rawPanName = m_panBone->getData().getName().buffer();
    const std::string camName = rawCamName ? rawCamName : "";
    const std::string panName = rawPanName ? rawPanName : "";
    const float px = m_panBone->getWorldX();
    const float py = m_panBone->getWorldY();
    float sx = std::hypot(scaleBone->getA(), scaleBone->getC());
    float sy = std::hypot(scaleBone->getB(), scaleBone->getD());
    if (sx == 0.0f) sx = 1.0f;
    if (sy == 0.0f) sy = 1.0f;
    if (!std::isfinite(px) || !std::isfinite(py)) return;

    if (!m_initialized || m_cameraBoneName != camName || m_panBoneName != panName) {
        m_cameraBoneName = camName;
        m_panBoneName = panName;
        m_anchorPanX = px;
        m_anchorPanY = py;
        m_anchorScaleX = sx;
        m_anchorScaleY = sy;
        m_prevPanX = px;
        m_prevPanY = py;
        m_prevScaleX = sx;
        m_prevScaleY = sy;
        m_cutSettleFrames = 2;
        m_offset = {0.0f, 0.0f, 1.0f};
        m_initialized = true;
        return;
    }

    const auto& trackCfg = cfg.maskCameraTrack;
    if (hasStartedIdle && trackCfg.resetOnIdle) {
        m_offset = {0.0f, 0.0f, 1.0f};
        return;
    }

    const bool isIdleAnim = hasStartedIdle ||
                            (track0AnimName.find("Idle") != std::string::npos &&
                             track0AnimName.find("Start") == std::string::npos);

    const MaskPhaseRule& phaseRule = (isIdleAnim || elapsedTime >= cfg.bokehZoomEnd)
                                         ? trackCfg.afterZoom
                                         : (elapsedTime >= cfg.bokehZoomStart)
                                               ? trackCfg.duringZoom
                                               : trackCfg.beforeZoom;

    if ((!phaseRule.pan && !phaseRule.zoom) || (isIdleAnim && trackCfg.resetOnIdle)) {
        m_anchorPanX = px;
        m_anchorPanY = py;
        m_anchorScaleX = sx;
        m_anchorScaleY = sy;
        m_prevPanX = px;
        m_prevPanY = py;
        m_prevScaleX = sx;
        m_prevScaleY = sy;
        m_cutSettleFrames = 0;
        m_offset = {0.0f, 0.0f, 1.0f};
        return;
    }

    if (canvasW <= 0.0f || canvasH <= 0.0f) return;

    spine::SkeletonData* skelData = skeleton->getData();
    const float sdW = skelData->getWidth();
    const float sdH = skelData->getHeight();
    const bool isCompactHeader = (sdW > 100.0f && sdH > 100.0f && sdW <= 2560.0f && sdH <= 1600.0f);
    const float baseWidth = isCompactHeader ? sdW : 2560.0f;
    const float baseHeight = isCompactHeader ? sdH : 1600.0f;
    const float customScale = std::max(0.01f, baseL2dScale);

    float orthoWidth = baseWidth / customScale;
    float orthoHeight = baseHeight / customScale;
    const float wr = canvasW / baseWidth;
    const float hr = canvasH / baseHeight;
    if (wr < hr) {
        orthoWidth = orthoHeight * (canvasW / canvasH);
    } else if (wr > hr) {
        orthoHeight = orthoWidth * (canvasH / canvasW);
    }

    const float panJump = std::hypot(px - m_prevPanX, py - m_prevPanY);
    const float scaleJump = std::max(std::abs(sx - m_prevScaleX), std::abs(sy - m_prevScaleY));
    const bool isCut = (panJump >= cfg.cameraCutPosThreshold) || (scaleJump >= cfg.cameraCutScaleThreshold);

    if (isCut) {
        m_anchorPanX = px;
        m_anchorPanY = py;
        m_anchorScaleX = sx;
        m_anchorScaleY = sy;
        m_cutSettleFrames = 2;
        m_cutCount += 1;
        m_offset = {0.0f, 0.0f, 1.0f};
    } else if (m_cutSettleFrames > 0) {
        m_anchorPanX = px;
        m_anchorPanY = py;
        m_anchorScaleX = sx;
        m_anchorScaleY = sy;
        m_cutSettleFrames -= 1;
        m_offset = {0.0f, 0.0f, 1.0f};
    } else {
        float nextX = 0.0f;
        float nextY = 0.0f;
        float nextScale = 1.0f;

        if (phaseRule.pan) {
            nextX = (px - m_anchorPanX) / std::max(1.0f, orthoWidth);
            nextY = -(py - m_anchorPanY) / std::max(1.0f, orthoHeight);
        } else {
            m_anchorPanX = px;
            m_anchorPanY = py;
        }

        if (phaseRule.zoom) {
            float baseZoom = 1.0f;
            if (phaseRule.absoluteZoom) {
                baseZoom = (sx + sy) * 0.5f;
            } else {
                const float worldScaleX = sx / std::max(0.01f, m_anchorScaleX);
                const float worldScaleY = sy / std::max(0.01f, m_anchorScaleY);
                baseZoom = (worldScaleX + worldScaleY) * 0.5f;
            }
            const float scaledZoom = 1.0f + (baseZoom - 1.0f) * phaseRule.zoomMultiplier;
            nextScale = std::clamp(scaledZoom, 0.4f, 3.5f);
        } else {
            m_anchorScaleX = sx;
            m_anchorScaleY = sy;
        }

        m_offset = {nextX, nextY, nextScale};
    }

    m_prevPanX = px;
    m_prevPanY = py;
    m_prevScaleX = sx;
    m_prevScaleY = sy;
}

} // namespace ba
