#include "spine/SpineCharacter.h"

#include <spine/spine.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <set>

namespace ba {

namespace fs = std::filesystem;

namespace {

constexpr float kDefaultMix = 0.2f;
constexpr float kDefaultIdleRDelayMs = 15000.0f;

inline const char* safeCStr(const spine::String& s) {
    return s.buffer() ? s.buffer() : "";
}

std::string pathToUtf8(const fs::path& p) {
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

bool readFileBytes(const fs::path& path, std::vector<unsigned char>& out) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    const std::streamsize size = ifs.tellg();
    if (size <= 0) return false;
    out.resize(static_cast<size_t>(size));
    ifs.seekg(0, std::ios::beg);
    return static_cast<bool>(ifs.read(reinterpret_cast<char*>(out.data()), size));
}

bool containsSubstring(const std::string& s, const char* sub) {
    return s.find(sub) != std::string::npos;
}

bool startsWith(const std::string& s, const char* prefix) {
    const size_t n = std::strlen(prefix);
    return s.size() >= n && s.compare(0, n, prefix) == 0;
}

bool startsWithCaseInsensitive(const std::string& s, const char* prefix) {
    const size_t n = std::strlen(prefix);
    if (s.size() < n) return false;
    for (size_t i = 0; i < n; ++i) {
        const char a = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
        const char b = static_cast<char>(std::tolower(static_cast<unsigned char>(prefix[i])));
        if (a != b) return false;
    }
    return true;
}

bool containsCaseInsensitive(const std::string& s, const char* needle) {
    std::string ls = s;
    std::string ln = needle;
    std::transform(ls.begin(), ls.end(), ls.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(ln.begin(), ln.end(), ln.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ls.find(ln) != std::string::npos;
}

void buildOrtho2d(float left, float bottom, float width, float height, float out[16]) {
    // Column-major matching spine-webgl Matrix4::ortho2d(left, bottom, width, height)
    // with [0, 1] clip-space Z mapped safely inside [0, 1] (z_in = 0 -> z_ndc = 0.5).
    const float right = left + width;
    const float top = bottom + height;
    std::memset(out, 0, sizeof(float) * 16);
    out[0] = 2.0f / (right - left);
    out[5] = 2.0f / (top - bottom);
    out[10] = 0.0f;
    out[12] = -(right + left) / (right - left);
    out[13] = -(top + bottom) / (top - bottom);
    out[14] = 0.5f;
    out[15] = 1.0f;
}

class LayerEventListener final : public spine::AnimationStateListenerObject {
public:
    using Callback = std::function<void(spine::AnimationState*, spine::EventType, spine::TrackEntry*, spine::Event*)>;
    explicit LayerEventListener(Callback cb) : m_cb(std::move(cb)) {}

    void callback(spine::AnimationState* state, spine::EventType type,
                  spine::TrackEntry* entry, spine::Event* event) override {
        if (m_cb) m_cb(state, type, entry, event);
    }

private:
    Callback m_cb;
};

} // namespace

SpineCharacter::SpineCharacter() = default;

SpineCharacter::~SpineCharacter() {
    unload();
}

float SpineCharacter::rand01() {
    uint32_t x = m_rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    m_rngState = x;
    return static_cast<float>(x & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

void SpineCharacter::unload() {
    m_suppressListenerEvents = true;
    m_deferredActions.clear();
    for (auto& l : m_ownedLayers) {
        if (l && l->state) {
            l->state->setListener(static_cast<spine::AnimationStateListenerObject*>(nullptr));
        }
    }

    m_scheduledTasks.clear();
    m_repeatingOverlays.clear();
    m_entryRepeatMap.clear();
    m_entryNextStatusMap.clear();
    clearPendingPatAfter();

    m_fadeTransition.active = false;
    m_fadeOpacity = 0.0f;
    m_zoomTransition.active = false;
    m_effectZoomScale = 1.0f;
    m_effectZoomOffsetX = 0.0f;
    m_effectZoomOffsetY = 0.0f;
    m_devCanvasZoom = 1.0f;
    m_pureMode = false;
    m_parallaxTargetX = 0.0f;
    m_parallaxTargetY = 0.0f;
    m_parallaxCurX = 0.0f;
    m_parallaxCurY = 0.0f;
    m_elapsedTime = 0.0f;
    m_lastIntroCutIdx = -1;
    m_firedFinalCutPost = false;
    m_talkActive = false;
    m_activeTalkSlots.clear();
    m_hasStartedIdle = false;
    m_isStartAnimPlaying = false;
    m_isIdleRPlaying = false;
    m_playedAdditionalOverlays = false;
    m_idleRTimerActive = false;
    m_idleRTimerRemaining = 0.0f;
    m_lastIdleRPoolIndex = -1;
    m_currentPatType = "pat2";

    m_touchBoneMap.clear();
    m_slotFxEntries.clear();
    m_idleAnimNames.clear();
    m_startTrack0Names.clear();
    m_deferrableIdleSlots.clear();
    m_talkSentences.clear();
    m_currentSentenceIndex = 0;
    m_animationNames.clear();
    m_currentTrack0Anim.clear();
    m_extraScenes.clear();
    m_sortedLayers.clear();
    m_student = nullptr;
    m_ownedLayers.clear();
    m_textureLoader.reset();
    m_cameraMaskLag.reset();
    m_parityStats = {};
    m_lastError.clear();
    m_suppressListenerEvents = false;
}

std::unique_ptr<SpineLayer> SpineCharacter::createLayer(const std::string& name,
                                                        const fs::path& skelPath,
                                                        const fs::path& atlasPath,
                                                        int zIndex,
                                                        bool isStudent) {
    std::vector<unsigned char> atlasBytes;
    if (!readFileBytes(atlasPath, atlasBytes)) {
        m_lastError = "Failed to read atlas: " + pathToUtf8(atlasPath);
        return nullptr;
    }

    const std::string dirUtf8 = pathToUtf8(atlasPath.parent_path());
    auto atlas = std::make_unique<spine::Atlas>(
        reinterpret_cast<const char*>(atlasBytes.data()),
        static_cast<int>(atlasBytes.size()),
        dirUtf8.c_str(),
        m_textureLoader.get(),
        true);

    if (atlas->getPages().size() == 0) {
        m_lastError = "Atlas has 0 pages: " + pathToUtf8(atlasPath);
        return nullptr;
    }

    bool isPma = false;
    auto& pages = atlas->getPages();
    for (size_t i = 0; i < pages.size(); ++i) {
        if (pages[i]->pma) {
            isPma = true;
            break;
        }
    }

    std::vector<unsigned char> skelBytes;
    if (!readFileBytes(skelPath, skelBytes)) {
        m_lastError = "Failed to read skel: " + pathToUtf8(skelPath);
        return nullptr;
    }

    spine::SkeletonBinary binary(atlas.get());
    binary.setScale(m_config.scale > 0.0f ? m_config.scale : 1.0f);
    spine::SkeletonData* rawData = binary.readSkeletonData(skelBytes.data(), static_cast<int>(skelBytes.size()));
    if (!rawData) {
        m_lastError = std::string("Failed to parse .skel: ") + binary.getError().buffer();
        return nullptr;
    }

    auto layer = std::make_unique<SpineLayer>();
    layer->name = name;
    layer->isStudent = isStudent;
    layer->zIndex = zIndex;
    layer->visible = true;
    layer->isPma = isPma;
    layer->atlas = std::move(atlas);
    layer->skeletonData.reset(rawData);
    layer->skeleton = std::make_unique<spine::Skeleton>(layer->skeletonData.get());
    layer->stateData = std::make_unique<spine::AnimationStateData>(layer->skeletonData.get());
    layer->stateData->setDefaultMix(kDefaultMix);
    layer->state = std::make_unique<spine::AnimationState>(layer->stateData.get());

    layer->skeleton->setToSetupPose();
    layer->skeleton->updateWorldTransform(spine::Physics_Reset);

    computeLayerBounds(*layer);
    detectSoftMask(*layer);
    updateLayerTransform(*layer);
    return layer;
}

void SpineCharacter::computeLayerBounds(SpineLayer& layer) const {
    spine::Skeleton* skel = layer.skeleton.get();
    float minX = std::numeric_limits<float>::infinity();
    float minY = std::numeric_limits<float>::infinity();
    float maxX = -std::numeric_limits<float>::infinity();
    float maxY = -std::numeric_limits<float>::infinity();
    spine::Vector<float> verts;

    auto& slots = skel->getSlots();
    for (size_t i = 0; i < slots.size(); ++i) {
        spine::Slot* slot = slots[i];
        if (!slot->getBone().isActive()) continue;
        spine::Attachment* att = slot->getAttachment();
        if (!att) continue;

        size_t len = 0;
        if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
            len = 8;
            verts.setSize(len, 0.0f);
            static_cast<spine::RegionAttachment*>(att)->computeWorldVertices(*slot, verts, 0, 2);
        } else if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
            auto* mesh = static_cast<spine::MeshAttachment*>(att);
            len = mesh->getWorldVerticesLength();
            verts.setSize(len, 0.0f);
            mesh->computeWorldVertices(*slot, 0, len, verts, 0, 2);
        } else if (att->getRTTI().isExactly(spine::ClippingAttachment::rtti)) {
            auto* clip = static_cast<spine::ClippingAttachment*>(att);
            len = clip->getWorldVerticesLength();
            verts.setSize(len, 0.0f);
            clip->computeWorldVertices(*slot, 0, len, verts, 0, 2);
        } else if (att->getRTTI().isExactly(spine::BoundingBoxAttachment::rtti)) {
            auto* bb = static_cast<spine::BoundingBoxAttachment*>(att);
            len = bb->getWorldVerticesLength();
            verts.setSize(len, 0.0f);
            bb->computeWorldVertices(*slot, 0, len, verts, 0, 2);
        }

        for (size_t v = 0; v < len; v += 2) {
            minX = std::min(minX, verts[v]);
            minY = std::min(minY, verts[v + 1]);
            maxX = std::max(maxX, verts[v]);
            maxY = std::max(maxY, verts[v + 1]);
        }
    }

    if (!std::isfinite(minX) || !std::isfinite(minY)) {
        float ox = 0.0f, oy = 0.0f, ow = 0.0f, oh = 0.0f;
        skel->getBounds(ox, oy, ow, oh, verts);
        minX = ox;
        minY = oy;
        maxX = ox + ow;
        maxY = oy + oh;
    }

    layer.bounds = {minX, minY, std::max(1.0f, maxX - minX), std::max(1.0f, maxY - minY)};
}

void SpineCharacter::detectSoftMask(SpineLayer& layer) const {
    layer.softMask = {};
    if (m_config.softMask.disabled) return;

    auto& drawOrder = layer.skeleton->getDrawOrder();
    const auto& smCfg = m_config.softMask;
    int bgMaskIdx = -1;
    int chaMaskIdx = -1;
    for (size_t i = 0; i < drawOrder.size(); ++i) {
        const char* name = drawOrder[i]->getData().getName().buffer();
        if (!name) continue;
        if (bgMaskIdx < 0 && smCfg.bgMaskSlot == name) bgMaskIdx = static_cast<int>(i);
        if (chaMaskIdx < 0 && smCfg.chaMaskSlot == name) chaMaskIdx = static_cast<int>(i);
    }

    if (bgMaskIdx < 0 || chaMaskIdx < 0) return;

    int bgLightStart = -1, bgLightEnd = -1;
    int chaLightStart = -1, chaLightEnd = -1;
    for (int i = 0; i < bgMaskIdx; ++i) {
        const char* name = drawOrder[i]->getData().getName().buffer();
        if (!name) continue;
        const std::string s(name);
        if (startsWith(s, smCfg.bgLightPrefix.c_str())) {
            if (bgLightStart < 0) bgLightStart = i;
            bgLightEnd = i;
        } else if (startsWith(s, smCfg.chaLightPrefix.c_str())) {
            if (chaLightStart < 0) chaLightStart = i;
            chaLightEnd = i;
        }
    }

    if (bgLightStart >= 0 && bgLightEnd >= bgLightStart &&
        chaLightStart >= 0 && chaLightEnd >= chaLightStart) {
        layer.softMask.valid = true;
        layer.softMask.bgMaskIdx = bgMaskIdx;
        layer.softMask.chaMaskIdx = chaMaskIdx;
        layer.softMask.bgLightStart = bgLightStart;
        layer.softMask.bgLightEnd = bgLightEnd;
        layer.softMask.chaLightStart = chaLightStart;
        layer.softMask.chaLightEnd = chaLightEnd;
        layer.softMask.softness = smCfg.softness;
    }
}

void SpineCharacter::rebuildSortedLayers() {
    m_sortedLayers.clear();
    m_sortedLayers.reserve(m_ownedLayers.size());
    for (const auto& l : m_ownedLayers) {
        if (l) m_sortedLayers.push_back(l.get());
    }
    std::stable_sort(m_sortedLayers.begin(), m_sortedLayers.end(),
                     [](const SpineLayer* a, const SpineLayer* b) { return a->zIndex < b->zIndex; });
}

void SpineCharacter::updateLayerTransform(SpineLayer& layer) {
    if (!layer.skeletonData || m_viewportW <= 0.0f || m_viewportH <= 0.0f) return;

    const float customScale = std::max(0.01f, m_cameraCfg.l2dScale * m_effectZoomScale * m_devCanvasZoom);
    const float offX = m_cameraCfg.l2dOffsetX + m_effectZoomOffsetX + m_parallaxCurX;
    const float offY = m_cameraCfg.l2dOffsetY + m_effectZoomOffsetY + m_parallaxCurY;

    const float sdW = layer.skeletonData->getWidth();
    const float sdH = layer.skeletonData->getHeight();
    const bool isCompactHeader = (sdW > 100.0f && sdH > 100.0f && sdW <= 2560.0f && sdH <= 1600.0f);

    const float baseWidth = isCompactHeader ? sdW : 2560.0f;
    const float baseHeight = isCompactHeader ? sdH : 1600.0f;
    const float localCenterX = isCompactHeader ? (layer.skeletonData->getX() + sdW * 0.5f) : 0.0f;
    const float localCenterY = isCompactHeader ? (layer.skeletonData->getY() + sdH * 0.5f) : 800.0f;

    const float wr = m_viewportW / baseWidth;
    const float hr = m_viewportH / baseHeight;
    float orthoWidth = baseWidth / customScale;
    float orthoHeight = baseHeight / customScale;
    if (wr < hr) {
        orthoWidth = orthoHeight * (m_viewportW / m_viewportH);
    } else if (wr > hr) {
        orthoHeight = orthoWidth * (m_viewportH / m_viewportW);
    }

    const float cssScale = m_viewportW / std::max(0.001f, orthoWidth);
    const float left = localCenterX - orthoWidth * 0.5f - offX / cssScale;
    const float bottom = localCenterY - orthoHeight * 0.5f + offY / cssScale;

    layer.orthoWidth = orthoWidth;
    layer.orthoHeight = orthoHeight;
    layer.left = left;
    layer.bottom = bottom;
    layer.cssScale = cssScale;
    layer.localCenterX = localCenterX;
    layer.localCenterY = localCenterY;
    buildOrtho2d(left, bottom, orthoWidth, orthoHeight, layer.mvp);
}

void SpineCharacter::resizeAllLayers() {
    for (auto* layer : m_sortedLayers) {
        if (layer) updateLayerTransform(*layer);
    }
    updateTouchBoneScreenPoints();
}

void SpineCharacter::resizeViewport(float width, float height) {
    m_viewportW = std::max(1.0f, width);
    m_viewportH = std::max(1.0f, height);
    resizeAllLayers();
}

void SpineCharacter::setCameraConfig(const ViewportCameraConfig& cam) {
    m_cameraCfg = cam;
    if (!m_cameraCfg.enableParallax) {
        m_parallaxTargetX = 0.0f;
        m_parallaxTargetY = 0.0f;
        m_parallaxCurX = 0.0f;
        m_parallaxCurY = 0.0f;
    }
    resizeAllLayers();
}

void SpineCharacter::setDevCanvasZoom(float zoom) {
    m_devCanvasZoom = std::clamp(zoom, 0.25f, 2.0f);
    resizeAllLayers();
}

void SpineCharacter::rebuildBoneAnchors() {
    captureInitialBoneAnchors();
}

void SpineCharacter::applyPoseNow() {
    if (!m_student || !m_student->state || !m_student->skeleton) return;
    m_student->state->apply(*m_student->skeleton);
    applySlotOverridesStep();
    m_student->skeleton->updateWorldTransform(spine::Physics_Update);
    updateTouchBoneScreenPoints();
}

void SpineCharacter::setParallaxPointer(float normX, float normY) {
    m_parallaxTargetX = std::clamp(normX, -1.0f, 1.0f);
    m_parallaxTargetY = std::clamp(normY, -1.0f, 1.0f);
}

void SpineCharacter::updateParallax(float dt) {
    if (!m_cameraCfg.enableParallax || m_cameraCfg.parallaxStrength <= 0.0f) {
        if (m_parallaxCurX != 0.0f || m_parallaxCurY != 0.0f) {
            m_parallaxCurX = 0.0f;
            m_parallaxCurY = 0.0f;
            resizeAllLayers();
        }
        return;
    }
    const float maxPx = 36.0f * m_cameraCfg.parallaxStrength;
    const float goalX = -m_parallaxTargetX * maxPx;
    const float goalY = -m_parallaxTargetY * maxPx;
    const float lerp = 1.0f - std::exp(-8.0f * std::max(0.0f, dt));
    const float nextX = m_parallaxCurX + (goalX - m_parallaxCurX) * lerp;
    const float nextY = m_parallaxCurY + (goalY - m_parallaxCurY) * lerp;
    if (std::abs(nextX - m_parallaxCurX) > 0.01f || std::abs(nextY - m_parallaxCurY) > 0.01f) {
        m_parallaxCurX = nextX;
        m_parallaxCurY = nextY;
        resizeAllLayers();
    }
}

void SpineCharacter::captureInitialBoneAnchors() {
    m_touchBoneMap.clear();
    if (!m_student || !m_student->skeleton) return;
    spine::Skeleton* skel = m_student->skeleton.get();

    for (const auto& actionKey : m_config.boneOrder) {
        auto it = m_config.boneBindings.find(actionKey);
        if (it == m_config.boneBindings.end()) continue;
        spine::Bone* hitBone = findBoneCaseInsensitive(skel, it->second.hitbox);
        if (!hitBone) continue;
        spine::Bone* ctrlBone = findBoneCaseInsensitive(skel, it->second.control);
        if (!ctrlBone) ctrlBone = hitBone;

        TouchBoneAnchor anchor;
        anchor.bone = hitBone;
        anchor.controlBone = ctrlBone;
        anchor.initialWorldX = hitBone->getWorldX();
        anchor.initialWorldY = hitBone->getWorldY();
        const float ws = std::hypot(hitBone->getA(), hitBone->getC());
        anchor.initialWorldScale = (ws > 0.0f) ? ws : 1.0f;
        m_touchBoneMap[actionKey] = anchor;
    }
    updateTouchBoneScreenPoints();
}

void SpineCharacter::updateTouchBoneScreenPoints() {
    if (!m_student) return;
    const float offX = m_cameraCfg.l2dOffsetX + m_effectZoomOffsetX + m_parallaxCurX;
    const float offY = m_cameraCfg.l2dOffsetY + m_effectZoomOffsetY + m_parallaxCurY;
    for (auto& [_, entry] : m_touchBoneMap) {
        entry.screenX = m_viewportW * 0.5f + offX +
                        (entry.initialWorldX - m_student->localCenterX) * m_student->cssScale;
        entry.screenY = m_viewportH * 0.5f + offY -
                        (entry.initialWorldY - m_student->localCenterY) * m_student->cssScale;
    }
}

void SpineCharacter::discoverTalkSentences() {
    m_talkSentences.clear();
    m_currentSentenceIndex = 0;
    if (!m_student || !m_student->skeletonData) return;

    std::unordered_set<std::string> allNames;
    allNames.reserve(m_animationNames.size());
    for (const auto& n : m_animationNames) allNames.insert(n);

    for (const auto& name : m_animationNames) {
        if (!startsWith(name, "Talk_")) continue;
        const size_t pos = name.rfind('_');
        if (pos == std::string::npos) continue;
        const std::string prefix = name.substr(0, pos);
        if ((allNames.contains(prefix + "_A") || allNames.contains(prefix + "_M")) &&
            std::find(m_talkSentences.begin(), m_talkSentences.end(), prefix) == m_talkSentences.end()) {
            m_talkSentences.push_back(prefix);
        }
    }
}

void SpineCharacter::applySlotOverrides(const std::vector<SlotOverrideRule>& rules) {
    for (auto& e : m_slotFxEntries) {
        if (!e.slot) continue;
        auto& c = e.slot->getColor();
        c.r = e.baseR;
        c.g = e.baseG;
        c.b = e.baseB;
        c.a = e.baseA;
    }
    m_slotFxEntries.clear();
    m_parityStats.slotOverrideMatchCount = 0;
    if (!m_student || !m_student->skeleton || rules.empty()) return;

    auto& slots = m_student->skeleton->getSlots();
    for (size_t i = 0; i < slots.size(); ++i) {
        spine::Slot* slot = slots[i];
        const char* rawName = slot->getData().getName().buffer();
        if (!rawName) continue;
        const std::string slotName(rawName);

        SlotFxEntry fx;
        bool matched = false;
        for (const auto& r : rules) {
            if (!matchSlotPattern(slotName, r.pattern)) continue;
            matched = true;
            if (r.hasVisible) {
                fx.hasVisible = true;
                fx.visible = r.visible;
            }
            if (r.hasAlphaMult) {
                fx.hasAlphaMult = true;
                fx.alphaMult = r.alphaMult;
            }
            if (r.hasForceAlpha) {
                fx.hasForceAlpha = true;
                fx.forceAlpha = r.forceAlpha;
            }
            if (r.hasTint) {
                fx.hasTint = true;
                fx.tint = r.tint;
            }
        }
        if (!matched) continue;

        const auto& setupCol = slot->getData().getColor();
        fx.slot = slot;
        fx.baseR = setupCol.r;
        fx.baseG = setupCol.g;
        fx.baseB = setupCol.b;
        fx.baseA = setupCol.a;
        fx.lastAppliedA = slot->getColor().a;
        m_slotFxEntries.push_back(fx);
    }
    m_parityStats.slotOverrideMatchCount = m_slotFxEntries.size();
}

void SpineCharacter::applySlotOverridesStep() {
    for (auto& fx : m_slotFxEntries) {
        if (!fx.slot) continue;
        auto& col = fx.slot->getColor();
        if (std::abs(col.a - fx.lastAppliedA) > 0.0001f) {
            fx.baseA = col.a;
        }
        if (fx.hasVisible && !fx.visible) {
            col.a = 0.0f;
            fx.lastAppliedA = 0.0f;
            continue;
        }
        if (fx.hasTint) {
            col.r = std::clamp(fx.tint[0], 0.0f, 1.0f);
            col.g = std::clamp(fx.tint[1], 0.0f, 1.0f);
            col.b = std::clamp(fx.tint[2], 0.0f, 1.0f);
        } else {
            col.r = fx.baseR;
            col.g = fx.baseG;
            col.b = fx.baseB;
        }
        if (fx.hasForceAlpha) {
            col.a = fx.forceAlpha;
        } else if (fx.hasAlphaMult) {
            col.a = std::clamp(fx.baseA * fx.alphaMult, 0.0f, 1.0f);
        } else {
            col.a = fx.baseA;
        }
        fx.lastAppliedA = col.a;
    }
}

bool SpineCharacter::load(std::unique_ptr<spine::TextureLoader> textureLoader,
                          const CharacterConfig& config,
                          bool playIntro) {
    unload();
    m_config = config;
    if (!config.valid) {
        m_lastError = config.errorMessage;
        return false;
    }
    if (!textureLoader) {
        m_lastError = "Null texture loader";
        return false;
    }

    m_textureLoader = std::move(textureLoader);

    // Load student layer
    auto studentLayer = createLayer(config.resourceId, config.skelPath, config.atlasPath, config.zIndex, true);
    if (!studentLayer) {
        unload();
        return false;
    }
    m_student = studentLayer.get();
    m_initialBounds = m_student->bounds;
    m_ownedLayers.push_back(std::move(studentLayer));

    // Load optional extraScenes
    std::error_code ec;
    for (const auto& sc : config.extraScenes) {
        fs::path sk = config.rootDir / fs::path(reinterpret_cast<const char8_t*>((sc.resourceName + ".skel").c_str()));
        fs::path at = config.rootDir / fs::path(reinterpret_cast<const char8_t*>((sc.resourceName + ".atlas").c_str()));
        if (!fs::exists(sk, ec) || !fs::exists(at, ec)) continue;
        auto extra = createLayer(sc.resourceName, sk, at, sc.zIndex, false);
        if (!extra) continue;
        SpineLayer* extraPtr = extra.get();
        extra->listener = std::make_unique<LayerEventListener>(
            [this](spine::AnimationState*, spine::EventType type, spine::TrackEntry* entry, spine::Event*) {
                if (!entry) return;
                if (type == spine::EventType_Dispose) {
                    m_entryRepeatMap.erase(entry);
                    m_entryNextStatusMap.erase(entry);
                    return;
                }
                if (m_suppressListenerEvents) return;
                if (type == spine::EventType_Complete || type == spine::EventType_Interrupt) {
                    if (auto it = m_entryRepeatMap.find(entry); it != m_entryRepeatMap.end()) {
                        const size_t idx = it->second;
                        m_entryRepeatMap.erase(it);
                        DeferredListenerAction act;
                        act.kind = DeferredListenerAction::Kind::RepeatingOverlayDone;
                        act.overlayIdx = idx;
                        m_deferredActions.push_back(std::move(act));
                    }
                }
                if (type == spine::EventType_End || type == spine::EventType_Complete) {
                    if (auto it = m_entryNextStatusMap.find(entry); it != m_entryNextStatusMap.end()) {
                        const EntryNextStatus ns = it->second;
                        m_entryNextStatusMap.erase(it);
                        DeferredListenerAction act;
                        act.kind = DeferredListenerAction::Kind::NextStatus;
                        act.str1 = ns.actionKey;
                        act.str2 = ns.nextStatus;
                        m_deferredActions.push_back(std::move(act));
                    }
                }
            });
        extra->state->setListener(extra->listener.get());
        m_extraScenes[sc.resourceName] = extraPtr;
        m_ownedLayers.push_back(std::move(extra));
    }

    rebuildSortedLayers();

    // Initialize camera defaults from project.json
    m_cameraCfg.l2dScale = config.defaultL2dScale;
    m_cameraCfg.l2dOffsetX = config.defaultL2dOffsetX;
    m_cameraCfg.l2dOffsetY = config.defaultL2dOffsetY;
    m_cameraCfg.enableParallax = config.defaultEnableParallax;
    m_cameraCfg.parallaxStrength = config.defaultParallaxStrength;
    resizeAllLayers();

    // Collect animation names
    auto& anims = m_student->skeletonData->getAnimations();
    m_animationNames.reserve(anims.size());
    for (size_t i = 0; i < anims.size(); ++i) {
        if (anims[i]) m_animationNames.emplace_back(safeCStr(anims[i]->getName()));
    }

    // Idle_R track index matching CharacterObject.js
    if (!m_config.playRule.idle_r.main.empty()) {
        m_idleRTrackIndex = std::clamp(m_config.playRule.idle_r.main.front().slot, 0, 32);
    } else if (!m_config.playRule.idle_r.pool.empty() && !m_config.playRule.idle_r.pool.front().main.empty()) {
        m_idleRTrackIndex = std::clamp(m_config.playRule.idle_r.pool.front().main.front().slot, 0, 32);
    } else {
        m_idleRTrackIndex = 3;
    }

    // Cache idle / start track0 names
    if (m_config.playRule.hasIdle) {
        for (const auto& i : m_config.playRule.idle) {
            if (i.slot == 0 && !i.name.empty()) m_idleAnimNames.insert(i.name);
        }
    } else {
        for (const auto& i : m_config.playRule.homeMain) {
            if (i.slot == 0 && i.loop && !i.name.empty()) m_idleAnimNames.insert(i.name);
        }
    }
    for (const auto& i : m_config.playRule.start) {
        if (i.slot == 0 && !i.name.empty()) m_startTrack0Names.insert(i.name);
    }

    // Student AnimationState listener (deferred value-only queue to prevent re-entrant EventQueue::drain UB)
    m_student->listener = std::make_unique<LayerEventListener>(
        [this](spine::AnimationState*, spine::EventType type, spine::TrackEntry* entry, spine::Event* event) {
            if (type == spine::EventType_Dispose) {
                if (entry) {
                    m_entryRepeatMap.erase(entry);
                    m_entryNextStatusMap.erase(entry);
                }
                return;
            }
            if (m_suppressListenerEvents) return;
            if (type == spine::EventType_Event && event) {
                const std::string strVal = safeCStr(event->getStringValue());
                const std::string evName = safeCStr(event->getData().getName());
                if (!strVal.empty() || !evName.empty()) {
                    DeferredListenerAction act;
                    act.kind = DeferredListenerAction::Kind::SpineEvent;
                    act.str1 = strVal;
                    act.str2 = evName;
                    m_deferredActions.push_back(std::move(act));
                }
                return;
            }
            if (!entry) return;
            const std::string name = entry->getAnimation() ? safeCStr(entry->getAnimation()->getName()) : "";

            if (type == spine::EventType_Interrupt) {
                if (auto it = m_entryRepeatMap.find(entry); it != m_entryRepeatMap.end()) {
                    const size_t idx = it->second;
                    m_entryRepeatMap.erase(it);
                    DeferredListenerAction act;
                    act.kind = DeferredListenerAction::Kind::RepeatingOverlayDone;
                    act.overlayIdx = idx;
                    m_deferredActions.push_back(std::move(act));
                }
                return;
            }

            if (type == spine::EventType_End) {
                if (!m_hasStartedIdle && isStartTrack0Entry(entry)) {
                    DeferredListenerAction act;
                    act.kind = DeferredListenerAction::Kind::StartComplete;
                    m_deferredActions.push_back(std::move(act));
                }
                return;
            }

            if (type == spine::EventType_Complete) {
                if (!m_hasStartedIdle && isStartTrack0Entry(entry)) {
                    DeferredListenerAction act;
                    act.kind = DeferredListenerAction::Kind::StartComplete;
                    m_deferredActions.push_back(std::move(act));
                }

                if (auto it = m_entryRepeatMap.find(entry); it != m_entryRepeatMap.end()) {
                    const size_t idx = it->second;
                    m_entryRepeatMap.erase(it);
                    DeferredListenerAction act;
                    act.kind = DeferredListenerAction::Kind::RepeatingOverlayDone;
                    act.overlayIdx = idx;
                    m_deferredActions.push_back(std::move(act));
                }

                if (m_isIdleRPlaying && entry->getTrackIndex() == m_idleRTrackIndex && name != "<empty>") {
                    DeferredListenerAction act;
                    act.kind = DeferredListenerAction::Kind::IdleRComplete;
                    m_deferredActions.push_back(std::move(act));
                }

                if (m_talkActive && !containsSubstring(name, "Idle")) {
                    const size_t pos = name.rfind('_');
                    const std::string prefix = (pos != std::string::npos) ? name.substr(0, pos) : "";
                    if (!prefix.empty() &&
                        std::find(m_talkSentences.begin(), m_talkSentences.end(), prefix) != m_talkSentences.end()) {
                        DeferredListenerAction act;
                        act.kind = DeferredListenerAction::Kind::TalkSlotComplete;
                        act.str1 = name;
                        act.trackIndex = entry->getTrackIndex();
                        m_deferredActions.push_back(std::move(act));
                    }
                }

                if (!m_pendingPatWaitAnims.empty()) {
                    DeferredListenerAction act;
                    act.kind = DeferredListenerAction::Kind::PatWaitAnimComplete;
                    act.str1 = name;
                    m_deferredActions.push_back(std::move(act));
                }

                if (auto it = m_entryNextStatusMap.find(entry); it != m_entryNextStatusMap.end()) {
                    const EntryNextStatus ns = it->second;
                    m_entryNextStatusMap.erase(it);
                    DeferredListenerAction act;
                    act.kind = DeferredListenerAction::Kind::NextStatus;
                    act.str1 = ns.actionKey;
                    act.str2 = ns.nextStatus;
                    m_deferredActions.push_back(std::move(act));
                }
            }
        });
    m_student->state->setListener(m_student->listener.get());

    discoverTalkSentences();
    applySlotOverrides(m_config.slotOverrides);
    captureInitialBoneAnchors();

    m_parityStats.layerCount = m_sortedLayers.size();
    m_parityStats.softMaskActive = m_student->softMask.valid;
    m_parityStats.introCutCount = m_config.introCuts.size();
    m_parityStats.idleRConfigured = m_config.playRule.idle_r.valid;
    m_parityStats.idleRPoolCount = m_config.playRule.idle_r.pool.size();

    begin(!playIntro);
    return true;
}

bool SpineCharacter::isStartTrack0Entry(spine::TrackEntry* entry) const {
    if (!entry || entry->getTrackIndex() != 0 || !entry->getAnimation()) return false;
    const std::string name = safeCStr(entry->getAnimation()->getName());
    if (!m_startTrack0Names.empty()) {
        return m_startTrack0Names.contains(name);
    }
    return containsSubstring(name, "Start");
}

SpineLayer* SpineCharacter::findSceneLayer(const std::string& sceneName) const {
    if (sceneName.empty()) return m_student;
    if (auto it = m_extraScenes.find(sceneName); it != m_extraScenes.end()) {
        return it->second;
    }
    return m_student;
}

std::vector<int> SpineCharacter::getInteractionSlots() const {
    std::set<int> slots;
    auto collect = [&](const InteractionPlayRule& r) {
        for (const auto* list : {&r.main, &r.after}) {
            for (const auto& item : *list) {
                if (item.scene.empty() && item.slot > 0 && item.slot <= 32) slots.insert(item.slot);
            }
        }
    };
    collect(m_config.playRule.pat1);
    if (m_config.playRule.hasPat2) collect(m_config.playRule.pat2);
    collect(m_config.playRule.look);
    collect(m_config.playRule.cheek);
    if (slots.empty()) return {1, 2};
    return std::vector<int>(slots.begin(), slots.end());
}

void SpineCharacter::begin(bool skipIntro) {
    m_scheduledTasks.clear();
    m_repeatingOverlays.clear();
    m_entryRepeatMap.clear();
    m_entryNextStatusMap.clear();
    clearPendingPatAfter();

    m_hasStartedIdle = false;
    m_isStartAnimPlaying = false;
    m_isIdleRPlaying = false;
    m_playedAdditionalOverlays = false;
    m_idleRTimerActive = false;
    m_idleRTimerRemaining = 0.0f;
    m_deferrableIdleSlots.clear();

    m_effectZoomScale = 1.0f;
    m_effectZoomOffsetX = 0.0f;
    m_effectZoomOffsetY = 0.0f;
    m_zoomTransition.active = false;
    m_fadeTransition.active = false;
    m_fadeOpacity = 0.0f;

    m_elapsedTime = 0.0f;
    m_lastIntroCutIdx = -1;
    m_firedFinalCutPost = false;
    m_cameraMaskLag.reset();
    resizeAllLayers();

    playHomeSequence(skipIntro);
    if (!skipIntro) {
        PlayEffectTrigger fadeIn;
        fadeIn.type = PlayEffectType::FadeIn;
        fadeIn.delay = 0.0f;
        fadeIn.hasDuration = true;
        fadeIn.duration = 0.4f;
        fadeIn.color = {1.0f, 1.0f, 1.0f};
        applyEffectNow(fadeIn);
    }
    if (m_bgmCallback) m_bgmCallback();
    update(0.0f);
}

void SpineCharacter::playHomeSequence(bool forceSkipIntro) {
    if (!m_student || !m_student->state || !m_student->skeletonData) return;

    const auto& pr = m_config.playRule;
    std::vector<PlayEntry> startList = pr.hasStart ? pr.start : std::vector<PlayEntry>{};
    std::vector<PlayEntry> additionalList = pr.additionalanim;
    bool hasIdle = pr.hasIdle;
    std::vector<PlayEntry> idleList = pr.idle;

    bool hasLegacyStartLike = false;
    for (const auto& i : startList) {
        if (containsCaseInsensitive(i.name, "Idle") && !containsCaseInsensitive(i.name, "Start")) {
            hasLegacyStartLike = true;
            break;
        }
    }

    if (!hasIdle && (pr.hasHome || hasLegacyStartLike)) {
        const auto& legacyList = !startList.empty() ? startList : pr.homeMain;
        std::vector<PlayEntry> legacyStart, legacyIdle, legacyOverlays;
        for (const auto& item : legacyList) {
            if (item.slot != 0) {
                legacyOverlays.push_back(item);
            } else if (containsCaseInsensitive(item.name, "Start") ||
                       (!item.loop && !containsCaseInsensitive(item.name, "Idle"))) {
                legacyStart.push_back(item);
            } else {
                legacyIdle.push_back(item);
            }
        }
        startList = std::move(legacyStart);
        idleList = std::move(legacyIdle);
        for (auto& ov : legacyOverlays) additionalList.push_back(std::move(ov));
        hasIdle = true;
    }

    // Clear all transient playback state, repeating overlays, idle_r timer, and tracks
    // BEFORE registering new repeating overlays or queueing animations (prevents spam leaks).
    m_scheduledTasks.clear();
    m_deferredActions.clear();
    m_repeatingOverlays.clear();
    m_parityStats.repeatingOverlayCount = 0;
    m_deferrableIdleSlots.clear();
    m_playedAdditionalOverlays = false;
    m_hasStartedIdle = false;
    m_isStartAnimPlaying = false;
    m_isIdleRPlaying = false;
    m_idleRTimerActive = false;
    m_idleRTimerRemaining = 0.0f;
    m_talkActive = false;
    m_activeTalkSlots.clear();
    m_entryRepeatMap.clear();
    m_entryNextStatusMap.clear();
    clearPendingPatAfter();
    m_cameraMaskLag.reset();

    m_suppressListenerEvents = true;
    m_student->state->clearTracks();
    for (auto& kv : m_extraScenes) {
        if (kv.second && kv.second->state) kv.second->state->clearTracks();
    }
    m_suppressListenerEvents = false;

    m_student->skeleton->setToSetupPose();
    m_student->skeleton->updateWorldTransform(spine::Physics_Reset);
    for (auto& kv : m_extraScenes) {
        if (kv.second && kv.second->skeleton) {
            kv.second->skeleton->setToSetupPose();
            kv.second->skeleton->updateWorldTransform(spine::Physics_Reset);
        }
    }

    std::vector<PlayEntry> additionalTrack0, normalAdditionalOverlays;
    for (const auto& item : additionalList) {
        if (item.slot == 0) {
            additionalTrack0.push_back(item);
        } else if (item.hasRepeatDelay) {
            startRepeatingIdleAnim(findSceneLayer(item.scene), item);
        } else {
            normalAdditionalOverlays.push_back(item);
        }
    }

    std::vector<PlayEntry> idleTrack0;
    for (const auto& item : idleList) {
        if (item.slot == 0) idleTrack0.push_back(item);
    }

    m_startTrack0Names.clear();
    for (const auto& item : startList) {
        if (item.slot == 0 && !item.name.empty()) m_startTrack0Names.insert(item.name);
    }

    if (forceSkipIntro) {
        for (const auto& item : startList) {
            if (item.slot != 0 || item.name.empty()) continue;
            SpineLayer* target = findSceneLayer(item.scene);
            if (!target || !target->skeletonData || !target->skeleton) continue;
            if (spine::Animation* anim = target->skeletonData->findAnimation(item.name.c_str())) {
                const float dur = anim->getDuration();
                anim->apply(*target->skeleton, dur, dur, false, nullptr, 1.0f,
                            spine::MixBlend_Replace, spine::MixDirection_In);
            }
        }

        std::vector<PlayEntry> skippedIdleTrack0;
        skippedIdleTrack0.reserve(idleTrack0.size());
        for (size_t idx = 0; idx < idleTrack0.size(); ++idx) {
            PlayEntry copy = idleTrack0[idx];
            copy.effects.erase(
                std::remove_if(copy.effects.begin(), copy.effects.end(), [](const PlayEffectTrigger& e) {
                    return e.type == PlayEffectType::FadeIn || e.type == PlayEffectType::FadeOut ||
                           e.type == PlayEffectType::ZoomIn || e.type == PlayEffectType::ZoomOut;
                }),
                copy.effects.end());
            if (idx == 0) {
                copy.hasMix = true;
                copy.mix = 0.0f;
            }
            skippedIdleTrack0.push_back(std::move(copy));
        }

        m_isStartAnimPlaying = false;
        const float targetEnd = std::max(m_config.bokehZoomEnd, m_config.glitterZoomEnd);
        if (m_elapsedTime < targetEnd + 0.01f) m_elapsedTime = targetEnd + 0.01f;

        std::vector<PlayEntry> combined;
        combined.insert(combined.end(), additionalTrack0.begin(), additionalTrack0.end());
        combined.insert(combined.end(), skippedIdleTrack0.begin(), skippedIdleTrack0.end());
        combined.insert(combined.end(), normalAdditionalOverlays.begin(), normalAdditionalOverlays.end());
        playEntries(combined, "none", "");
        onStartComplete();
        return;
    }

    bool hasStartTrack0 = false;
    for (const auto& item : startList) {
        if (item.slot == 0 && m_student->skeletonData->findAnimation(item.name.c_str())) {
            hasStartTrack0 = true;
            break;
        }
    }

    m_isStartAnimPlaying = hasStartTrack0;
    std::vector<PlayEntry> combined;
    combined.insert(combined.end(), startList.begin(), startList.end());
    combined.insert(combined.end(), additionalTrack0.begin(), additionalTrack0.end());
    combined.insert(combined.end(), idleTrack0.begin(), idleTrack0.end());
    combined.insert(combined.end(), normalAdditionalOverlays.begin(), normalAdditionalOverlays.end());
    playEntries(combined, "none", "");

    if (!hasStartTrack0) {
        onStartComplete();
    }
}

void SpineCharacter::skipActiveIntro() {
    if (!m_isStartAnimPlaying) return;
    m_scheduledTasks.clear();
    m_effectZoomScale = 1.0f;
    m_effectZoomOffsetX = 0.0f;
    m_effectZoomOffsetY = 0.0f;
    m_zoomTransition.active = false;
    m_fadeTransition.active = false;
    m_fadeOpacity = 0.0f;
    playHomeSequence(true);
    resizeAllLayers();
}

void SpineCharacter::onStartComplete() {
    m_isStartAnimPlaying = false;
    m_hasStartedIdle = true;
    startIdleRTimer();

    if (m_playedAdditionalOverlays) return;
    m_playedAdditionalOverlays = true;

    std::vector<PlayEntry> normalOverlays;
    for (const auto& item : m_config.playRule.idle) {
        if (item.slot <= 0) continue;
        if (item.hasRepeatDelay) {
            startRepeatingIdleAnim(findSceneLayer(item.scene), item);
        } else {
            normalOverlays.push_back(item);
        }
    }
    if (!normalOverlays.empty()) {
        playEntries(normalOverlays, "none", "");
    }
}

void SpineCharacter::startIdleRTimer() {
    m_idleRTimerActive = false;
    m_idleRTimerRemaining = 0.0f;
    if (!m_hasStartedIdle || m_interactionBusy) return;
    const auto& ir = m_config.playRule.idle_r;
    if (!ir.valid) return;

    float delayMs = kDefaultIdleRDelayMs;
    if (ir.hasDelayMs) {
        delayMs = ir.delayMinMs + rand01() * (ir.delayMaxMs - ir.delayMinMs);
    }
    m_idleRTimerActive = true;
    m_idleRTimerRemaining = std::max(0.0f, delayMs * 0.001f);
}

void SpineCharacter::interruptIdleR(float mixDuration) {
    m_idleRTimerActive = false;
    m_idleRTimerRemaining = 0.0f;
    if (!m_student || !m_student->state) return;
    spine::TrackEntry* cur = m_student->state->getCurrent(m_idleRTrackIndex);
    if (cur && cur->getAnimation() && std::string(safeCStr(cur->getAnimation()->getName())) != "<empty>") {
        m_student->state->setEmptyAnimation(m_idleRTrackIndex, mixDuration);
    }
    m_isIdleRPlaying = false;
}

void SpineCharacter::interruptDeferrableIdleOverlays() {
    if (!m_student || !m_student->state || m_deferrableIdleSlots.empty()) return;
    for (int slot : m_deferrableIdleSlots) {
        spine::TrackEntry* cur = m_student->state->getCurrent(slot);
        if (cur && cur->getAnimation() && std::string(safeCStr(cur->getAnimation()->getName())) != "<empty>") {
            m_student->state->setEmptyAnimation(slot, 0.0f);
        }
    }
}

bool SpineCharacter::canRunDeferrableOverlay(const RepeatingIdleAnim& ov) const {
    if (!ov.item.deferOnInteraction || ov.target != m_student) return true;
    if (!m_hasStartedIdle || m_isStartAnimPlaying || m_isIdleRPlaying || m_interactionBusy) return false;
    if (!m_student || !m_student->state) return false;
    spine::TrackEntry* t0 = m_student->state->getCurrent(0);
    const std::string t0Name = (t0 && t0->getAnimation()) ? safeCStr(t0->getAnimation()->getName()) : "";
    if (!startsWithCaseInsensitive(t0Name, "Idle") || containsCaseInsensitive(t0Name, "Start")) return false;
    auto& tracks = m_student->state->getTracks();
    for (size_t t = 1; t < tracks.size(); ++t) {
        if (static_cast<int>(t) == ov.item.slot) continue;
        spine::TrackEntry* cur = tracks[t];
        if (cur && cur->getAnimation() &&
            std::string(safeCStr(cur->getAnimation()->getName())) != "<empty>" &&
            !cur->isComplete()) {
            return false;
        }
    }
    return true;
}

void SpineCharacter::startRepeatingIdleAnim(SpineLayer* target, const PlayEntry& item) {
    if (!target || !target->skeletonData || item.slot < 0 || item.slot > 32 ||
        !target->skeletonData->findAnimation(item.name.c_str())) {
        return;
    }
    if (item.deferOnInteraction && target == m_student) {
        m_deferrableIdleSlots.insert(item.slot);
    }
    RepeatingIdleAnim ov;
    ov.target = target;
    ov.item = item;
    ov.waitSec = item.hasDelay ? std::max(0.0f, item.delay) : 0.0f;
    ov.waitingTimer = true;
    m_repeatingOverlays.push_back(std::move(ov));
    m_parityStats.repeatingOverlayCount = m_repeatingOverlays.size();
}

void SpineCharacter::triggerRepeatingIdleAnim(size_t idx) {
    if (idx >= m_repeatingOverlays.size()) return;
    auto& ov = m_repeatingOverlays[idx];
    if (!ov.target || !ov.target->state) return;

    const auto& item = ov.item;
    if (item.slot < 0 || item.slot > 32) {
        rescheduleRepeatingIdleAnim(idx);
        return;
    }
    spine::TrackEntry* firstEntry = ov.target->state->setAnimation(item.slot, item.name.c_str(), false);
    if (!firstEntry) {
        rescheduleRepeatingIdleAnim(idx);
        return;
    }
    if (item.hasMix) firstEntry->setMixDuration(item.mix);
    if (item.hasSpeed) firstEntry->setTimeScale(item.speed);

    spine::TrackEntry* lastEntry = firstEntry;
    if (item.hasExtraLoop) {
        const int range = item.extraLoopMax - item.extraLoopMin + 1;
        const int extraCount = item.extraLoopMin + static_cast<int>(rand01() * static_cast<float>(range));
        for (int i = 0; i < extraCount; ++i) {
            const float nextMix = item.hasMix ? std::max(0.0f, item.mix) : kDefaultMix;
            const float dur = lastEntry->getAnimation() ? lastEntry->getAnimation()->getDuration() : 0.0f;
            const float nextDelay = std::max(0.001f, dur - nextMix);
            spine::TrackEntry* extra = ov.target->state->addAnimation(item.slot, item.name.c_str(), false, nextDelay);
            if (extra) {
                if (item.hasMix) extra->setMixDuration(item.mix);
                if (item.hasSpeed) extra->setTimeScale(item.speed);
                lastEntry = extra;
            }
        }
    }

    const float outMix = item.hasOutroMix ? std::max(0.0f, item.outroMix) : 0.0f;
    const float lastDur = lastEntry->getAnimation() ? lastEntry->getAnimation()->getDuration() : 0.0f;
    const float clearDelay = outMix > 0.0f ? std::max(0.0f, lastDur) : 0.0f;
    spine::TrackEntry* emptyEntry = ov.target->state->addEmptyAnimation(item.slot, outMix, clearDelay);

    ov.waitingTimer = false;
    if (emptyEntry) {
        m_entryRepeatMap[firstEntry] = idx;
        if (lastEntry != firstEntry) m_entryRepeatMap[lastEntry] = idx;
        m_entryRepeatMap[emptyEntry] = idx;
    } else {
        m_entryRepeatMap[lastEntry] = idx;
    }
}

void SpineCharacter::rescheduleRepeatingIdleAnim(size_t idx) {
    if (idx >= m_repeatingOverlays.size()) return;
    auto& ov = m_repeatingOverlays[idx];
    if (ov.waitingTimer) return;
    ov.waitingTimer = true;
    const float lo = ov.item.repeatDelayMin;
    const float hi = ov.item.repeatDelayMax;
    ov.waitSec = std::max(0.0f, lo + rand01() * (hi - lo));
}

int SpineCharacter::playEntries(const std::vector<PlayEntry>& entries,
                                const std::string& actionKey,
                                const std::string& status) {
    std::unordered_set<std::string> initializedSlots;
    int queuedCount = 0;

    for (const auto& item : entries) {
        if (item.slot < 0 || item.slot > 32) continue;
        SpineLayer* target = findSceneLayer(item.scene);
        if (!target || !target->skeletonData || !target->state) continue;

        const std::string slotKey = (item.scene.empty() ? "student" : item.scene) + "_" + std::to_string(item.slot);
        spine::TrackEntry* te = nullptr;

        if (item.name != "None" && item.name != "Empty") {
            if (!target->skeletonData->findAnimation(item.name.c_str())) continue;

            bool isQueued = false;
            if (!initializedSlots.contains(slotKey) && !(item.hasDelay && item.delay != 0.0f)) {
                const bool skipEmptyIntro = item.hasMix && item.mix <= 0.0f;
                if (item.slot > 0 && !target->state->getCurrent(item.slot) && !skipEmptyIntro) {
                    target->state->setEmptyAnimation(item.slot, 0.0f);
                    te = target->state->addAnimation(item.slot, item.name.c_str(), item.loop, 0.0f);
                } else {
                    te = target->state->setAnimation(item.slot, item.name.c_str(), item.loop);
                }
                initializedSlots.insert(slotKey);
            } else {
                isQueued = true;
                te = target->state->addAnimation(item.slot, item.name.c_str(), item.loop,
                                                 item.hasDelay ? item.delay : 0.0f);
            }

            if (te) {
                if (item.hasMix) {
                    if (isQueued) {
                        te->setMixDuration(item.mix, item.hasDelay ? item.delay : 0.0f);
                    } else {
                        te->setMixDuration(item.mix);
                    }
                }
                if (item.hasSpeed) te->setTimeScale(item.speed);
                if (item.slot > 0 && status == "main") {
                    te->setMixAttachmentThreshold(0.5f);
                    te->setAlphaAttachmentThreshold(0.5f);
                }
                if (item.hasDuration) {
                    const float st = item.hasStart ? item.start : 0.0f;
                    te->setAnimationStart(st);
                    te->setAnimationEnd(st + item.duration);
                } else {
                    if (item.hasStart) te->setAnimationStart(item.start);
                    if (item.hasEnd) te->setAnimationEnd(item.end);
                }
            }
        } else {
            te = target->state->addEmptyAnimation(item.slot,
                                                  item.hasMix ? item.mix : kDefaultMix,
                                                  item.hasDelay ? item.delay : 0.0f);
        }

        if (!te) continue;
        if (item.audio.valid) {
            const float delaySec = item.audio.hasDelay ? std::max(0.0f, item.audio.delay - te->getTrackTime()) : 0.0f;
            if (item.audio.name.empty()) {
                if (delaySec <= 0.0f) {
                    if (m_bgmCallback) m_bgmCallback();
                } else {
                    m_scheduledTasks.push_back({delaySec, [this]() {
                        if (m_bgmCallback) m_bgmCallback();
                    }});
                }
            } else if (m_eventCallback) {
                const std::string evName = item.audio.name;
                if (delaySec <= 0.0f) {
                    m_eventCallback(evName, "");
                } else {
                    m_scheduledTasks.push_back({delaySec, [this, evName]() {
                        if (m_eventCallback) m_eventCallback(evName, "");
                    }});
                }
            }
        }
        if (!item.effects.empty()) {
            scheduleEffects(item.effects, te->getTrackTime());
        }
        if (!item.nextStatus.empty() && m_extraScenes.contains(item.scene)) {
            m_entryNextStatusMap[te] = {actionKey, item.nextStatus};
        }
        ++queuedCount;
    }

    return queuedCount;
}

void SpineCharacter::scheduleEffects(const std::vector<PlayEffectTrigger>& effects, float trackTime) {
    for (const auto& eff : effects) {
        const float delaySec = std::max(0.0f, eff.delay - trackTime);
        if (delaySec <= 0.0f) {
            applyEffectNow(eff);
        } else {
            m_scheduledTasks.push_back({delaySec, [this, eff]() { applyEffectNow(eff); }});
        }
    }
}

void SpineCharacter::applyEffectNow(const PlayEffectTrigger& eff) {
    switch (eff.type) {
    case PlayEffectType::ObjectShow:
        for (const auto& tgt : eff.targets) {
            if (auto it = m_extraScenes.find(tgt); it != m_extraScenes.end()) it->second->visible = true;
            else if (m_student) m_student->visible = true;
        }
        break;
    case PlayEffectType::ObjectHide:
        for (const auto& tgt : eff.targets) {
            if (auto it = m_extraScenes.find(tgt); it != m_extraScenes.end()) it->second->visible = false;
            else if (m_student) m_student->visible = false;
        }
        break;
    case PlayEffectType::FadeIn: {
        const float dur = eff.hasDuration ? std::max(0.0f, eff.duration) : 0.2f;
        m_fadeColor = eff.color;
        if (dur <= 0.0f) {
            m_fadeOpacity = 0.0f;
            m_fadeTransition.active = false;
        } else {
            m_fadeOpacity = 1.0f;
            m_fadeTransition = {true, 1.0f, 0.0f, 0.0f, dur};
        }
        break;
    }
    case PlayEffectType::FadeOut: {
        const float dur = eff.hasDuration ? std::max(0.0f, eff.duration) : 0.2f;
        m_fadeColor = eff.color;
        if (dur <= 0.0f) {
            m_fadeOpacity = 1.0f;
            m_fadeTransition.active = false;
        } else {
            m_fadeOpacity = 0.0f;
            m_fadeTransition = {true, 0.0f, 1.0f, 0.0f, dur};
        }
        break;
    }
    case PlayEffectType::ZoomIn:
    case PlayEffectType::ZoomOut: {
        const bool isOut = (eff.type == PlayEffectType::ZoomOut);
        const float targetScale = eff.hasScale ? std::max(0.2f, eff.scale) : (isOut ? 1.0f : 1.35f);
        const float targetOffX = eff.hasX ? eff.x : (isOut ? 0.0f : m_effectZoomOffsetX);
        const float targetOffY = eff.hasY ? eff.y : (isOut ? 0.0f : m_effectZoomOffsetY);
        const float dur = eff.hasDuration ? std::max(0.0f, eff.duration) : 0.6f;
        if (dur <= 0.0f) {
            m_effectZoomScale = targetScale;
            m_effectZoomOffsetX = targetOffX;
            m_effectZoomOffsetY = targetOffY;
            m_zoomTransition.active = false;
            resizeAllLayers();
        } else {
            m_zoomTransition = {true, m_effectZoomScale, targetScale,
                                m_effectZoomOffsetX, m_effectZoomOffsetY,
                                targetOffX, targetOffY, 0.0f, dur};
        }
        break;
    }
    }
}

void SpineCharacter::updateScheduledEffects(float dt) {
    if (dt <= 0.0f) return;

    if (!m_scheduledTasks.empty()) {
        std::vector<ScheduledTask> remaining;
        std::vector<std::function<void()>> ready;
        for (auto& task : m_scheduledTasks) {
            task.remainingSec -= dt;
            if (task.remainingSec <= 0.0f) ready.push_back(std::move(task.run));
            else remaining.push_back(std::move(task));
        }
        m_scheduledTasks = std::move(remaining);
        for (auto& fn : ready) {
            if (fn) fn();
        }
    }

    if (m_fadeTransition.active) {
        auto& tr = m_fadeTransition;
        tr.elapsedSec += dt;
        const float p = std::clamp(tr.elapsedSec / tr.durationSec, 0.0f, 1.0f);
        const float eased = p * p * (3.0f - 2.0f * p);
        m_fadeOpacity = tr.startOpacity + (tr.targetOpacity - tr.startOpacity) * eased;
        if (p >= 1.0f) {
            m_fadeOpacity = tr.targetOpacity;
            tr.active = false;
        }
    }

    if (m_zoomTransition.active) {
        auto& tr = m_zoomTransition;
        tr.elapsedSec += dt;
        const float p = std::clamp(tr.elapsedSec / tr.durationSec, 0.0f, 1.0f);
        const float eased = p * p * (3.0f - 2.0f * p);
        m_effectZoomScale = tr.startScale + (tr.targetScale - tr.startScale) * eased;
        m_effectZoomOffsetX = tr.startOffsetX + (tr.targetOffsetX - tr.startOffsetX) * eased;
        m_effectZoomOffsetY = tr.startOffsetY + (tr.targetOffsetY - tr.startOffsetY) * eased;
        resizeAllLayers();
        if (p >= 1.0f) {
            m_effectZoomScale = tr.targetScale;
            m_effectZoomOffsetX = tr.targetOffsetX;
            m_effectZoomOffsetY = tr.targetOffsetY;
            tr.active = false;
            resizeAllLayers();
        }
    }

    m_parityStats.maxFadeAlpha = std::max(m_parityStats.maxFadeAlpha, m_fadeOpacity);
    m_parityStats.minZoomScale = std::min(m_parityStats.minZoomScale, m_effectZoomScale);
    m_parityStats.maxZoomScale = std::max(m_parityStats.maxZoomScale, m_effectZoomScale);
}

void SpineCharacter::updateIntroCuts() {
    if (m_config.introCuts.empty() || m_hasStartedIdle) return;
    const auto& cuts = m_config.introCuts;
    int cutIdx = -1;
    for (size_t i = 0; i < cuts.size(); ++i) {
        if (m_elapsedTime >= cuts[i].start && m_elapsedTime < cuts[i].end) {
            cutIdx = static_cast<int>(i);
            break;
        }
    }
    if (cutIdx == -1 && m_elapsedTime >= cuts.back().end) {
        cutIdx = static_cast<int>(cuts.size());
    }
    if (m_lastIntroCutIdx != -1 && cutIdx != m_lastIntroCutIdx && cutIdx > m_lastIntroCutIdx) {
        const int nextCutArg = (cutIdx >= static_cast<int>(cuts.size())) ? 0 : cutIdx;
        const bool hasSeed = (cutIdx < static_cast<int>(cuts.size())) && cuts[cutIdx].hasSeed;
        const int seed = hasSeed ? cuts[cutIdx].seed : 0;
        m_cameraMaskLag.reset();
        ++m_parityStats.introCutTransitions;
        if (m_introCutCallback) m_introCutCallback(nextCutArg, hasSeed, seed);
    }
    if (!m_firedFinalCutPost && cutIdx >= static_cast<int>(cuts.size())) {
        m_firedFinalCutPost = true;
        if (m_config.postProcessCutTransition) {
            ++m_parityStats.finalCutPostTriggers;
            if (m_finalCutPostCallback) m_finalCutPostCallback(m_config.postProcessCutTransitionMs);
        }
    }
    if (cutIdx != -1) m_lastIntroCutIdx = cutIdx;
}

void SpineCharacter::spineAnimationControl(const std::string& actionKey, const std::string& status) {
    if (status == "main" || actionKey == "none") {
        clearPendingPatAfter();
    }
    if (actionKey == "none" && status == "main") {
        playHomeSequence(false);
        return;
    }

    const bool isInteract = (actionKey == "pat" || actionKey == "pat1" || actionKey == "pat2" ||
                             actionKey == "look" || actionKey == "cheek");
    if (status == "main" && isInteract) {
        interruptIdleR(0.2f);
        interruptDeferrableIdleOverlays();
    }

    std::string ruleKey = (actionKey == "none") ? "home" : actionKey;
    if (ruleKey == "pat1" && !m_touchBoneMap.contains("pat2")) {
        if (status == "main") {
            m_currentPatType = m_config.playRule.hasPat2
                                   ? ((m_currentPatType == "pat1") ? "pat2" : "pat1")
                                   : "pat1";
        }
        ruleKey = m_currentPatType;
    }

    const InteractionPlayRule* rule = nullptr;
    if (ruleKey == "pat" || ruleKey == "pat1") rule = &m_config.playRule.pat1;
    else if (ruleKey == "pat2" && m_config.playRule.hasPat2) rule = &m_config.playRule.pat2;
    else if (ruleKey == "look") rule = &m_config.playRule.look;
    else if (ruleKey == "cheek") rule = &m_config.playRule.cheek;

    if (!rule) return;
    const auto& items = (status == "after") ? rule->after : rule->main;
    if (items.empty()) return;

    if (status == "after" && (ruleKey == "pat" || ruleKey == "pat1" || ruleKey == "pat2")) {
        const bool shouldWait = (ruleKey == "pat2") ? m_config.patWaitStartPat2 : m_config.patWaitStartPat1;
        if (shouldWait && m_student && m_student->state) {
            m_pendingPatWaitAnims.clear();
            for (const auto& item : rule->main) {
                if (!item.scene.empty() || item.name == "None" || item.loop) continue;
                spine::TrackEntry* cur = m_student->state->getCurrent(item.slot);
                if (cur && cur->getAnimation() && item.name == safeCStr(cur->getAnimation()->getName()) &&
                    !cur->isComplete()) {
                    m_pendingPatWaitAnims.emplace_back(item.slot, item.name);
                }
            }
            if (!m_pendingPatWaitAnims.empty()) {
                m_pendingPatAfter = items;
                m_pendingPatActionKey = actionKey;
                return;
            }
        }
    }

    if (status == "main" && isInteract && m_student && m_student->state) {
        std::unordered_set<int> usedSlots;
        for (const auto& it : items) {
            if (it.scene.empty()) usedSlots.insert(it.slot);
        }
        for (int slot : getInteractionSlots()) {
            if (usedSlots.contains(slot)) continue;
            spine::TrackEntry* cur = m_student->state->getCurrent(slot);
            if (!cur) continue;
            const std::string cname = cur->getAnimation() ? safeCStr(cur->getAnimation()->getName()) : "";
            if (cname == "<empty>" && !cur->getMixingFrom()) {
                m_student->state->clearTrack(slot);
            } else if (slot >= 2 || cname == "<empty>") {
                m_student->state->setEmptyAnimation(slot, 0.0f);
            } else {
                m_student->state->setEmptyAnimation(slot, kDefaultMix);
            }
        }
    }

    playEntries(items, actionKey, status);
}

void SpineCharacter::playAnimation(const std::string& animName, int trackIndex, bool loop) {
    if (!m_student || !m_student->state || !m_student->skeletonData) return;
    if (trackIndex < 0 || trackIndex > 32) return;
    if (!m_student->skeletonData->findAnimation(animName.c_str())) return;
    if (trackIndex == 0) {
        // Hard-reset all transient state, timers, and higher tracks (Idle_01_R, overlays, talk)
        // so spamming Reset Idle + Track 0 animations never mixes stale entries or fires Idle_01_R mid-intro.
        m_scheduledTasks.clear();
        m_deferredActions.clear();
        m_repeatingOverlays.clear();
        m_parityStats.repeatingOverlayCount = 0;
        m_deferrableIdleSlots.clear();
        m_entryRepeatMap.clear();
        m_entryNextStatusMap.clear();
        clearPendingPatAfter();
        m_talkActive = false;
        m_activeTalkSlots.clear();
        m_idleRTimerActive = false;
        m_idleRTimerRemaining = 0.0f;
        m_isIdleRPlaying = false;
        m_playedAdditionalOverlays = false;
        m_cameraMaskLag.reset();

        m_effectZoomScale = 1.0f;
        m_effectZoomOffsetX = 0.0f;
        m_effectZoomOffsetY = 0.0f;
        m_zoomTransition.active = false;
        m_fadeTransition.active = false;
        m_fadeOpacity = 0.0f;
        resizeAllLayers();

        // Suppress listener events and clear ALL tracks before setAnimation so Spine 4.2
        // does not create a _mixingFrom chain from the previous Track 0 entry or leave Track 1..32 running.
        m_suppressListenerEvents = true;
        m_student->state->clearTracks();
        for (auto& kv : m_extraScenes) {
            if (kv.second && kv.second->state) kv.second->state->clearTracks();
        }
        m_suppressListenerEvents = false;

        m_student->skeleton->setToSetupPose();
        m_student->skeleton->updateWorldTransform(spine::Physics_Reset);

        const bool isStartAnim = (m_startTrack0Names.count(animName) > 0);
        m_isStartAnimPlaying = isStartAnim;
        // Keep m_hasStartedIdle = true during explicit DevTools Track 0 preview so Start_Idle_01
        // completion/looping does not auto-trigger onStartComplete() -> Idle_01_R on top of the preview.
        m_hasStartedIdle = true;

        if (!isStartAnim) {
            const auto& startList = m_config.playRule.start;
            for (const auto& item : startList) {
                if (item.slot != 0 || item.name.empty()) continue;
                SpineLayer* target = findSceneLayer(item.scene);
                if (!target || !target->skeletonData || !target->skeleton) continue;
                if (target != m_student) {
                    target->skeleton->setToSetupPose();
                    target->skeleton->updateWorldTransform(spine::Physics_Reset);
                }
                if (spine::Animation* anim = target->skeletonData->findAnimation(item.name.c_str())) {
                    const float dur = anim->getDuration();
                    anim->apply(*target->skeleton, dur, dur, false, nullptr, 1.0f,
                                spine::MixBlend_Replace, spine::MixDirection_In);
                }
            }
        }

        // Restore non-repeating ambient overlays (e.g. Cloud_00_R on slot 3) cleanly.
        std::vector<PlayEntry> ambientOverlays;
        for (const auto& item : m_config.playRule.additionalanim) {
            if (item.slot > 0 && !item.hasRepeatDelay) {
                ambientOverlays.push_back(item);
            }
        }
        if (!ambientOverlays.empty()) {
            playEntries(ambientOverlays, "none", "");
        }

        for (auto& kv : m_extraScenes) {
            SpineLayer* extra = kv.second;
            if (!extra || !extra->state || !extra->skeletonData || !extra->skeleton) continue;
            if (extra->skeletonData->findAnimation(animName.c_str())) {
                extra->skeleton->setToSetupPose();
                extra->skeleton->updateWorldTransform(spine::Physics_Reset);
                if (spine::TrackEntry* ee = extra->state->setAnimation(0, animName.c_str(), loop)) {
                    ee->setMixDuration(0.0f);
                    ee->setTimeScale(1.0f);
                }
            }
        }
    }
    if (spine::TrackEntry* entry = m_student->state->setAnimation(trackIndex, animName.c_str(), loop)) {
        if (trackIndex == 0) entry->setMixDuration(0.0f);
        entry->setTimeScale(1.0f);
    }
    if (trackIndex == 0) {
        m_currentTrack0Anim = animName;
        m_student->state->apply(*m_student->skeleton);
        applySlotOverridesStep();
        m_student->skeleton->updateWorldTransform(spine::Physics_Reset);
        updateTouchBoneScreenPoints();
        return;
    }
    applyPoseNow();
}

void SpineCharacter::clearTrack(int trackIndex) {
    if (!m_student || !m_student->state || trackIndex < 0 || trackIndex > 32) return;
    m_student->state->clearTrack(trackIndex);
    applyPoseNow();
}

void SpineCharacter::setTrackPaused(int trackIndex, bool paused) {
    if (!m_student || !m_student->state || trackIndex < 0 || trackIndex > 32) return;
    if (spine::TrackEntry* entry = m_student->state->getCurrent(trackIndex)) {
        entry->setTimeScale(paused ? 0.0f : 1.0f);
    }
}

void SpineCharacter::seekTrack(int trackIndex, float timeSec) {
    if (!m_student || !m_student->state || trackIndex < 0 || trackIndex > 32) return;
    spine::TrackEntry* entry = m_student->state->getCurrent(trackIndex);
    if (!entry || !entry->getAnimation()) return;
    const float duration = std::max(0.0f, entry->getAnimation()->getDuration());
    const float clamped = std::clamp(std::isfinite(timeSec) ? timeSec : 0.0f, 0.0f, duration);
    entry->setTrackTime(clamped);
    if (trackIndex == 0) {
        m_student->skeleton->setToSetupPose();
        const std::string curName = safeCStr(entry->getAnimation()->getName());
        const bool isStartAnim = (m_startTrack0Names.count(curName) > 0);
        if (!isStartAnim) {
            for (const auto& item : m_config.playRule.start) {
                if (item.slot != 0 || item.name.empty()) continue;
                SpineLayer* target = findSceneLayer(item.scene);
                if (!target || !target->skeletonData || !target->skeleton) continue;
                if (spine::Animation* anim = target->skeletonData->findAnimation(item.name.c_str())) {
                    const float dur = anim->getDuration();
                    anim->apply(*target->skeleton, dur, dur, false, nullptr, 1.0f,
                                spine::MixBlend_Replace, spine::MixDirection_In);
                }
            }
        }
    }
    applyPoseNow();
}

SpineCharacter::TrackInfo SpineCharacter::getTrackInfo(int trackIndex) const {
    TrackInfo info;
    if (!m_student || !m_student->state || trackIndex < 0 || trackIndex > 32) return info;
    spine::TrackEntry* entry = m_student->state->getCurrent(trackIndex);
    if (!entry || !entry->getAnimation()) return info;
    info.name = safeCStr(entry->getAnimation()->getName());
    info.duration = std::max(0.0f, entry->getAnimation()->getDuration());
    info.loop = entry->getLoop();
    info.paused = (entry->getTimeScale() == 0.0f);
    float t = entry->getTrackTime();
    if (info.duration > 0.0f) {
        t = info.loop ? std::fmod(std::max(0.0f, t), info.duration) : std::min(std::max(0.0f, t), info.duration);
    } else {
        t = 0.0f;
    }
    info.time = t;
    return info;
}

void SpineCharacter::resetToIdlePose() {
    if (!m_student || !m_student->state || !m_student->skeletonData) return;
    m_scheduledTasks.clear();
    m_effectZoomScale = 1.0f;
    m_effectZoomOffsetX = 0.0f;
    m_effectZoomOffsetY = 0.0f;
    m_zoomTransition.active = false;
    m_fadeTransition.active = false;
    m_fadeOpacity = 0.0f;
    for (auto& kv : m_extraScenes) {
        if (kv.second && kv.second->skeleton) kv.second->skeleton->setToSetupPose();
    }
    playHomeSequence(true);
    resizeAllLayers();
    applyPoseNow();
}

void SpineCharacter::setPureMode(bool enabled) {
    m_pureMode = enabled;
    if (m_pureMode) {
        stopIdleR();
        if (auto it = m_touchBoneMap.find("look"); it != m_touchBoneMap.end()) {
            spine::Bone* lookBone = it->second.controlBone ? it->second.controlBone : it->second.bone;
            if (lookBone) {
                lookBone->setX(lookBone->getData().getX());
                lookBone->setY(lookBone->getData().getY());
            }
        }
        applyPoseNow();
    } else {
        startIdleRTimer();
    }
}

void SpineCharacter::playInteractionRule(const std::vector<PlayEntry>& entries) {
    clearPendingPatAfter();
    playEntries(entries, "interact", "main");
}

void SpineCharacter::clearPendingPatAfter() {
    m_pendingPatAfter.clear();
    m_pendingPatWaitAnims.clear();
    m_pendingPatActionKey = "pat";
}

void SpineCharacter::endPatInteraction() {
    clearPendingPatAfter();
    spineAnimationControl("pat1", "after");
}

std::string SpineCharacter::spineTalkAnimationControl() {
    clearPendingPatAfter();
    interruptIdleR(0.2f);
    interruptDeferrableIdleOverlays();
    if (m_talkSentences.empty()) {
        startIdleRTimer();
        return {};
    }
    const std::string prefix = m_talkSentences[m_currentSentenceIndex];
    m_currentSentenceIndex = (m_currentSentenceIndex + 1) % m_talkSentences.size();
    if (!playTalkAnimation(prefix)) {
        startIdleRTimer();
        return {};
    }
    return prefix;
}

bool SpineCharacter::playTalkAnimation(const std::string& talkPrefix) {
    clearPendingPatAfter();
    if (!m_student || !m_student->state || !m_student->skeletonData || talkPrefix.empty()) return false;

    const auto& talkMix = m_config.playRule.talkMix;
    auto buildEntry = [&](const std::string& animName, int fallbackSlot) {
        PlayEntry e;
        e.name = animName;
        e.slot = fallbackSlot;
        e.loop = false;
        if (auto it = talkMix.find(animName); it != talkMix.end()) {
            if (it->second.slot > 0) e.slot = it->second.slot;
            if (it->second.hasIn) {
                e.hasMix = true;
                e.mix = it->second.inMix;
            }
        }
        return e;
    };

    const std::vector<PlayEntry> target = {
        buildEntry(talkPrefix + "_M", 1),
        buildEntry(talkPrefix + "_A", 2),
    };
    const int queued = playEntries(target, "talk", "main");
    if (queued > 0) {
        m_talkActive = true;
        m_activeTalkSlots.clear();
        for (const auto& e : target) {
            if (e.slot >= 0 && e.slot <= 32 &&
                std::find(m_activeTalkSlots.begin(), m_activeTalkSlots.end(), e.slot) == m_activeTalkSlots.end()) {
                m_activeTalkSlots.push_back(e.slot);
            }
        }
        return true;
    }
    return false;
}

void SpineCharacter::clearTalkTracks() {
    m_talkActive = false;
    if (!m_student || !m_student->state) return;
    const std::vector<int> slots = m_activeTalkSlots.empty()
                                       ? std::vector<int>{1, 2}
                                       : m_activeTalkSlots;
    for (int t : slots) {
        if (t < 0 || t > 32) continue;
        spine::TrackEntry* cur = m_student->state->getCurrent(t);
        float outMix = 0.25f;
        if (cur && cur->getAnimation()) {
            if (auto it = m_config.playRule.talkMix.find(safeCStr(cur->getAnimation()->getName()));
                it != m_config.playRule.talkMix.end() && it->second.hasOut) {
                outMix = it->second.outMix;
            }
        }
        m_student->state->setEmptyAnimation(t, outMix);
    }
    m_activeTalkSlots.clear();
}

bool SpineCharacter::isTrack0Idle() const {
    if (!m_hasStartedIdle || m_isStartAnimPlaying || !m_student || !m_student->state) return false;
    spine::TrackEntry* cur = m_student->state->getCurrent(0);
    const std::string track0Name = (cur && cur->getAnimation())
                                       ? safeCStr(cur->getAnimation()->getName())
                                       : "";
    if (!m_idleAnimNames.empty()) {
        return m_idleAnimNames.contains(track0Name);
    }
    return startsWith(track0Name, "Idle") && !startsWith(track0Name, "Start_");
}

void SpineCharacter::replayIntro() {
    begin(false);
}

void SpineCharacter::playIdle() {
    begin(true);
}

void SpineCharacter::setEventCallback(std::function<void(const std::string&, const std::string&)> cb) {
    m_eventCallback = std::move(cb);
}

void SpineCharacter::setTalkCompleteCallback(std::function<void()> cb) {
    m_talkCompleteCallback = std::move(cb);
}

void SpineCharacter::setBgmCallback(std::function<void()> cb) {
    m_bgmCallback = std::move(cb);
}

void SpineCharacter::setIntroCutCallback(std::function<void(int, bool, int)> cb) {
    m_introCutCallback = std::move(cb);
}

void SpineCharacter::setFinalCutPostCallback(std::function<void(float)> cb) {
    m_finalCutPostCallback = std::move(cb);
}

void SpineCharacter::flushDeferredListenerActions() {
    int passes = 0;
    while (!m_deferredActions.empty() && passes++ < 64) {
        std::vector<DeferredListenerAction> batch;
        batch.swap(m_deferredActions);
        for (auto& a : batch) {
            switch (a.kind) {
            case DeferredListenerAction::Kind::SpineEvent:
                if (m_eventCallback) m_eventCallback(a.str1, a.str2);
                break;
            case DeferredListenerAction::Kind::StartComplete:
                if (!m_hasStartedIdle) onStartComplete();
                break;
            case DeferredListenerAction::Kind::RepeatingOverlayDone:
                if (a.overlayIdx < m_repeatingOverlays.size()) {
                    rescheduleRepeatingIdleAnim(a.overlayIdx);
                }
                break;
            case DeferredListenerAction::Kind::IdleRComplete:
                if (m_isIdleRPlaying && m_student && m_student->state) {
                    const float outMix = m_config.playRule.idle_r.hasOutroMix
                                             ? m_config.playRule.idle_r.outroMix
                                             : kDefaultMix;
                    m_student->state->setEmptyAnimation(m_idleRTrackIndex, outMix);
                    m_isIdleRPlaying = false;
                    startIdleRTimer();
                }
                break;
            case DeferredListenerAction::Kind::TalkSlotComplete: {
                if (!m_talkActive || !m_student || !m_student->state) break;
                const std::vector<int> slots = m_activeTalkSlots.empty()
                                                   ? std::vector<int>{1, 2}
                                                   : m_activeTalkSlots;
                bool otherRunning = false;
                for (int s : slots) {
                    if (s == a.trackIndex || s < 0 || s > 32) continue;
                    spine::TrackEntry* other = m_student->state->getCurrent(s);
                    if (other && other->getAnimation() &&
                        startsWith(safeCStr(other->getAnimation()->getName()), "Talk_") &&
                        !other->isComplete()) {
                        otherRunning = true;
                        break;
                    }
                }
                if (!otherRunning) {
                    for (int t : slots) {
                        if (t < 0 || t > 32) continue;
                        spine::TrackEntry* cur = m_student->state->getCurrent(t);
                        if (cur && cur->getAnimation() &&
                            startsWith(safeCStr(cur->getAnimation()->getName()), "Talk_")) {
                            const std::string cname = safeCStr(cur->getAnimation()->getName());
                            float outMix = kDefaultMix;
                            if (auto it = m_config.playRule.talkMix.find(cname);
                                it != m_config.playRule.talkMix.end() && it->second.hasOut) {
                                outMix = it->second.outMix;
                            }
                            m_student->state->setEmptyAnimation(t, outMix);
                        }
                    }
                    m_talkActive = false;
                    m_activeTalkSlots.clear();
                    if (m_talkCompleteCallback) m_talkCompleteCallback();
                    startIdleRTimer();
                }
                break;
            }
            case DeferredListenerAction::Kind::PatWaitAnimComplete:
                if (!m_pendingPatWaitAnims.empty()) {
                    const size_t removed = std::erase_if(
                        m_pendingPatWaitAnims,
                        [&](const auto& p) { return p.second == a.str1; });
                    if (removed > 0 && m_pendingPatWaitAnims.empty() && !m_pendingPatAfter.empty()) {
                        auto pending = std::move(m_pendingPatAfter);
                        const std::string actKey = m_pendingPatActionKey;
                        m_pendingPatAfter.clear();
                        m_pendingPatActionKey = "pat";
                        playEntries(pending, actKey, "after");
                    }
                }
                break;
            case DeferredListenerAction::Kind::NextStatus:
                spineAnimationControl(a.str1, a.str2);
                break;
            }
        }
    }
}

void SpineCharacter::update(float dtSeconds,
                            const std::function<void()>& preApplyHook,
                            const std::function<void()>& preTransformHook) {
    if (!m_student || !m_student->skeleton || !m_student->state) return;
    const float dt = std::max(0.0f, dtSeconds);

    m_elapsedTime += dt;
    updateParallax(dt);
    updateIntroCuts();
    updateScheduledEffects(dt);

    // Step idle_r timer
    if (m_idleRTimerActive && !m_interactionBusy && m_hasStartedIdle) {
        m_idleRTimerRemaining -= dt;
        if (m_idleRTimerRemaining <= 0.0f) {
            m_idleRTimerActive = false;
            const auto& ir = m_config.playRule.idle_r;
            if (!ir.pool.empty()) {
                std::vector<size_t> cands;
                float totalW = 0.0f;
                for (size_t i = 0; i < ir.pool.size(); ++i) {
                    if (ir.pool.size() > 1 && static_cast<int>(i) == m_lastIdleRPoolIndex) continue;
                    cands.push_back(i);
                    totalW += ir.pool[i].weight;
                }
                if (!cands.empty()) {
                    float r = rand01() * totalW;
                    size_t picked = cands.back();
                    for (size_t ci : cands) {
                        r -= ir.pool[ci].weight;
                        if (r <= 0.0f) {
                            picked = ci;
                            break;
                        }
                    }
                    m_lastIdleRPoolIndex = static_cast<int>(picked);
                    interruptDeferrableIdleOverlays();
                    playEntries(ir.pool[picked].main, "idle_r", "");
                    m_isIdleRPlaying = true;
                    ++m_parityStats.idleRTriggerCount;
                }
            } else if (!ir.main.empty()) {
                interruptDeferrableIdleOverlays();
                playEntries(ir.main, "idle_r", "");
                m_isIdleRPlaying = true;
                ++m_parityStats.idleRTriggerCount;
            }
        }
    }

    // Step repeating idle overlays
    for (size_t i = 0; i < m_repeatingOverlays.size(); ++i) {
        auto& ov = m_repeatingOverlays[i];
        if (!ov.waitingTimer) continue;
        ov.waitSec -= dt;
        if (ov.waitSec <= 0.0f) {
            if (!canRunDeferrableOverlay(ov)) {
                ov.waitSec = 0.4f;
            } else {
                triggerRepeatingIdleAnim(i);
            }
        }
    }

    // Safety prune for deferred pat.after
    if (!m_pendingPatWaitAnims.empty()) {
        std::erase_if(m_pendingPatWaitAnims, [&](const auto& p) {
            spine::TrackEntry* cur = m_student->state->getCurrent(p.first);
            return !cur || !cur->getAnimation() ||
                   p.second != safeCStr(cur->getAnimation()->getName()) ||
                   cur->isComplete();
        });
        if (m_pendingPatWaitAnims.empty() && !m_pendingPatAfter.empty()) {
            auto pending = std::move(m_pendingPatAfter);
            const std::string actKey = m_pendingPatActionKey;
            m_pendingPatAfter.clear();
            m_pendingPatActionKey = "pat";
            playEntries(pending, actKey, "after");
        }
    }

    // Update all sorted layers (exact SpineCanvas.vue loop), flushing deferred callbacks outside EventQueue::drain()
    for (auto* layer : m_sortedLayers) {
        if (!layer || !layer->visible || !layer->skeleton || !layer->state) {
            if (layer && layer->isStudent && preApplyHook) preApplyHook();
            continue;
        }
        layer->state->update(dt);
        flushDeferredListenerActions();
        if (!layer->skeleton || !layer->state) continue;
        layer->skeleton->update(dt);
        if (layer->isStudent && preApplyHook) preApplyHook();
        layer->state->apply(*layer->skeleton);
        flushDeferredListenerActions();
        if (!layer->skeleton || !layer->state) continue;
        if (layer->isStudent) {
            if (preTransformHook) preTransformHook();
            applySlotOverridesStep();
        }
        layer->skeleton->updateWorldTransform(spine::Physics_Update);
    }

    if (spine::TrackEntry* t0 = m_student->state->getCurrent(0)) {
        if (t0->getAnimation()) m_currentTrack0Anim = safeCStr(t0->getAnimation()->getName());
    }

    // Update bone-anchored cameraMaskLag
    const std::string track0ForLag = m_hasStartedIdle ? "" : m_currentTrack0Anim;
    m_cameraMaskLag.update(m_student->skeleton.get(),
                           track0ForLag,
                           m_hasStartedIdle,
                           m_config,
                           m_cameraCfg.l2dScale,
                           m_viewportW,
                           m_viewportH,
                           m_elapsedTime);

    const auto& ml = m_cameraMaskLag.offset();
    m_parityStats.minMaskLagX = std::min(m_parityStats.minMaskLagX, ml.x);
    m_parityStats.maxMaskLagX = std::max(m_parityStats.maxMaskLagX, ml.x);
    m_parityStats.minMaskLagY = std::min(m_parityStats.minMaskLagY, ml.y);
    m_parityStats.maxMaskLagY = std::max(m_parityStats.maxMaskLagY, ml.y);
    m_parityStats.minMaskLagScale = std::min(m_parityStats.minMaskLagScale, ml.scale);
    m_parityStats.maxMaskLagScale = std::max(m_parityStats.maxMaskLagScale, ml.scale);
}

float SpineCharacter::track0Time() const {
    if (!m_student || !m_student->state) return 0.0f;
    if (spine::TrackEntry* t0 = m_student->state->getCurrent(0)) return t0->getTrackTime();
    return 0.0f;
}

bool SpineCharacter::getFadeOverlay(float outRgba[4]) const {
    if (m_fadeOpacity <= 0.001f) return false;
    outRgba[0] = m_fadeColor[0];
    outRgba[1] = m_fadeColor[1];
    outRgba[2] = m_fadeColor[2];
    outRgba[3] = std::clamp(m_fadeOpacity, 0.0f, 1.0f);
    return true;
}

void SpineCharacter::worldToScreen(float wx, float wy, float& outSX, float& outSY) const {
    if (!m_student) {
        outSX = m_viewportW * 0.5f;
        outSY = m_viewportH * 0.5f;
        return;
    }
    const float nx = (wx - m_student->left) / std::max(0.001f, m_student->orthoWidth);
    const float ny = (wy - m_student->bottom) / std::max(0.001f, m_student->orthoHeight);
    outSX = nx * m_viewportW;
    outSY = (1.0f - ny) * m_viewportH;
}

void SpineCharacter::screenToWorld(float sx, float sy, float& outWX, float& outWY) const {
    if (!m_student) {
        outWX = 0.0f;
        outWY = 0.0f;
        return;
    }
    const float nx = sx / std::max(1.0f, m_viewportW);
    const float ny = 1.0f - (sy / std::max(1.0f, m_viewportH));
    outWX = m_student->left + nx * m_student->orthoWidth;
    outWY = m_student->bottom + ny * m_student->orthoHeight;
}

SpineCharacter::MemorialBubbleAnchor SpineCharacter::computeSpeechBubbleAnchor(
    float dpiScale,
    const std::string& tailOverride,
    float offsetX1080,
    float offsetY1080) const {
    MemorialBubbleAnchor out;
    if (!m_student || !m_student->skeleton || m_viewportW < 1.0f || m_viewportH < 1.0f) {
        return out;
    }
    const float vpW = m_viewportW;
    const float vpH = m_viewportH;
    const float sc = std::clamp(dpiScale, 0.75f, 2.5f);
    const float refScale = vpH / 1080.0f;

    bool hasFace = false;
    float faceX = vpW * 0.5f;
    float faceY = vpH * 0.45f;
    float faceHalfW = vpW * 0.11f;

    auto isOnScreen = [&](float sx, float sy) {
        return std::isfinite(sx) && std::isfinite(sy) &&
               sx >= vpW * 0.04f && sx <= vpW * 0.96f &&
               sy >= vpH * 0.04f && sy <= vpH * 0.92f;
    };

    // Static projection using base camera offset only (no live bone wobble or parallax jitter)
    auto staticWorldToScreen = [&](float wx, float wy, float& outSX, float& outSY) {
        outSX = vpW * 0.5f + m_cameraCfg.l2dOffsetX + (wx - m_student->localCenterX) * m_student->cssScale;
        outSY = vpH * 0.5f + m_cameraCfg.l2dOffsetY - (wy - m_student->localCenterY) * m_student->cssScale;
    };

    // Tier 1: Resolved interactive face/head bones from touchBoneMap (static rest pose)
    static constexpr const char* kPriorityKeys[] = {"look", "cheek", "chin", "pat1", "pat", "pat2", "talk"};
    for (const char* key : kPriorityKeys) {
        auto it = m_touchBoneMap.find(key);
        if (it == m_touchBoneMap.end()) continue;
        float sx = it->second.screenX;
        float sy = it->second.screenY;
        staticWorldToScreen(it->second.initialWorldX, it->second.initialWorldY, sx, sy);
        if (isOnScreen(sx, sy)) {
            hasFace = true;
            faceX = sx;
            faceY = sy;
            if (std::strcmp(key, "pat1") == 0 || std::strcmp(key, "pat") == 0 || std::strcmp(key, "pat2") == 0) {
                faceY += vpH * 0.06f; // pat bone sits on crown of head; nudge down toward cheek level
            }
            break;
        }
    }

    // Tier 2: Bone-name-independent slot/attachment fallback (eye/mouth/face/head slots)
    if (!hasFace) {
        auto toLowerStr = [](const char* s) {
            std::string r(s ? s : "");
            for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return r;
        };
        auto scanSlots = [&](bool faceOnly) -> bool {
            float minX = std::numeric_limits<float>::max();
            float maxX = std::numeric_limits<float>::lowest();
            float minY = std::numeric_limits<float>::max();
            float maxY = std::numeric_limits<float>::lowest();
            int count = 0;
            spine::Vector<float> verts;
            auto& slots = m_student->skeleton->getDrawOrder();
            for (size_t i = 0; i < slots.size(); ++i) {
                spine::Slot* slot = slots[i];
                if (!slot || slot->getColor().a <= 0.01f) continue;
                spine::Attachment* att = slot->getAttachment();
                if (!att) continue;
                const std::string sname = toLowerStr(slot->getData().getName().buffer());
                const bool isFaceSlot = (sname.find("eye") != std::string::npos ||
                                         sname.find("mouth") != std::string::npos ||
                                         sname.find("face") != std::string::npos ||
                                         sname.find("cheek") != std::string::npos ||
                                         sname.find("brow") != std::string::npos);
                const bool isHeadSlot = isFaceSlot || (sname.find("head") != std::string::npos);
                if (faceOnly ? !isFaceSlot : !isHeadSlot) continue;

                size_t numFloats = 0;
                if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
                    auto* reg = static_cast<spine::RegionAttachment*>(att);
                    verts.setSize(8, 0.0f);
                    reg->computeWorldVertices(*slot, verts, 0, 2);
                    numFloats = 8;
                } else if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
                    auto* mesh = static_cast<spine::MeshAttachment*>(att);
                    const size_t n = mesh->getWorldVerticesLength();
                    if (n >= 4) {
                        verts.setSize(n, 0.0f);
                        mesh->computeWorldVertices(*slot, 0, n, verts, 0, 2);
                        numFloats = n;
                    }
                }
                for (size_t v = 0; v + 1 < numFloats; v += 2) {
                    float sx = 0.0f, sy = 0.0f;
                    worldToScreen(verts[v], verts[v + 1], sx, sy);
                    if (std::isfinite(sx) && std::isfinite(sy)) {
                        minX = std::min(minX, sx);
                        maxX = std::max(maxX, sx);
                        minY = std::min(minY, sy);
                        maxY = std::max(maxY, sy);
                        ++count;
                    }
                }
            }
            if (count > 0) {
                const float cx = (minX + maxX) * 0.5f;
                const float cy = (minY + maxY) * 0.5f;
                if (isOnScreen(cx, cy)) {
                    faceX = cx;
                    faceY = cy;
                    faceHalfW = std::max(faceHalfW, (maxX - minX) * 0.5f);
                    return true;
                }
            }
            return false;
        };
        hasFace = scanSlots(true) || scanSlots(false);
    }

    // Tier 3 / Safe placement: apply tail override or choose open side of face
    out.valid = true;
    const float halfClear = std::clamp(faceHalfW * 1.15f,
                                       std::max(110.0f * sc, vpW * 0.09f),
                                       vpW * 0.20f);
    const float baseFaceY = std::clamp(faceY - vpH * 0.02f, vpH * 0.14f, vpH * 0.78f);

    float baseX = vpW * 0.5f;
    float baseY = vpH * 0.80f;
    int chosenTail = -1;

    if (tailOverride == "left") {
        chosenTail = 0; // bubble on right, tail points left
        baseX = hasFace ? (faceX + halfClear) : (vpW * 0.5f);
        baseY = hasFace ? baseFaceY : (vpH * 0.80f);
    } else if (tailOverride == "right") {
        chosenTail = 1; // bubble on left, tail points right
        baseX = hasFace ? (faceX - halfClear) : (vpW * 0.5f);
        baseY = hasFace ? baseFaceY : (vpH * 0.80f);
    } else if (tailOverride == "none") {
        chosenTail = -1;
        baseX = hasFace ? faceX : (vpW * 0.5f);
        baseY = hasFace ? baseFaceY : (vpH * 0.80f);
    } else if (hasFace) {
        const float minRoom = 220.0f * sc;
        const float rightAnchorX = faceX + halfClear;
        const float leftAnchorX = faceX - halfClear;
        const bool rightFits = (vpW - rightAnchorX) >= minRoom;
        const bool leftFits = leftAnchorX >= minRoom;
        const bool preferRight = (faceX < vpW * 0.48f);

        float bx = vpW * 0.5f;
        if (preferRight && rightFits) {
            chosenTail = 0;
            bx = rightAnchorX;
        } else if (!preferRight && leftFits) {
            chosenTail = 1;
            bx = leftAnchorX;
        } else if (rightFits) {
            chosenTail = 0;
            bx = rightAnchorX;
        } else if (leftFits) {
            chosenTail = 1;
            bx = leftAnchorX;
        }

        if (chosenTail >= 0) {
            baseX = std::clamp(bx, 24.0f * sc, vpW - 24.0f * sc);
            baseY = baseFaceY;
        }
    }

    const float pad = 16.0f * sc;
    out.tailSide = chosenTail;
    out.x = std::clamp(baseX + offsetX1080 * refScale, pad, std::max(pad, vpW - pad));
    out.y = std::clamp(baseY + offsetY1080 * refScale, pad, std::max(pad, vpH - pad));
    return out;
}

float SpineCharacter::effectiveCamX() const {
    return m_student ? (m_student->left + m_student->orthoWidth * 0.5f) : 0.0f;
}

float SpineCharacter::effectiveCamY() const {
    return m_student ? (m_student->bottom + m_student->orthoHeight * 0.5f) : 0.0f;
}

float SpineCharacter::effectiveCamZoom() const {
    return m_student ? m_student->cssScale : 1.0f;
}

} // namespace ba
