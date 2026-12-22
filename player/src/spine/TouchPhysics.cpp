#include "spine/TouchPhysics.h"
#include "spine/SpineCharacter.h"

#include <spine/spine.h>

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace ba {

namespace fs = std::filesystem;

namespace {

std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

std::string pathToUtf8(const fs::path& p) {
    const std::u8string u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

fs::path utf8ToPath(const std::string& s) {
    return fs::path(reinterpret_cast<const char8_t*>(s.c_str()));
}

size_t utf8CountCodepoints(const std::string& s) {
    size_t count = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

std::string normalizeAnimKey(std::string name) {
    if (name.size() >= 2 && name[name.size() - 2] == '_') {
        const char last = name.back();
        if (last == 'A' || last == 'a' || last == 'M' || last == 'm') {
            name.resize(name.size() - 2);
        }
    }
    return toLowerAscii(std::move(name));
}

bool matchBonePattern(const std::string& boneName, const std::string& pattern) {
    if (pattern.empty()) return false;
    if (pattern.back() == '*') {
        const std::string_view prefix(pattern.data(), pattern.size() - 1);
        return boneName.size() >= prefix.size() &&
               boneName.compare(0, prefix.size(), prefix.data(), prefix.size()) == 0;
    }
    return boneName == pattern;
}

// Matches /^(.+_\d+)_1$/i
bool stripTrailingPart1(const std::string& key, std::string& outBase) {
    if (key.size() < 4 || !key.ends_with("_1")) return false;
    const std::string stem = key.substr(0, key.size() - 2);
    size_t i = stem.size();
    while (i > 0 && stem[i - 1] >= '0' && stem[i - 1] <= '9') --i;
    if (i < stem.size() && i > 1 && stem[i - 1] == '_') {
        outBase = stem;
        return true;
    }
    return false;
}

// Matches /^(.+_\d+)$/i
bool endsWithUnderscoreDigits(const std::string& key) {
    size_t i = key.size();
    while (i > 0 && key[i - 1] >= '0' && key[i - 1] <= '9') --i;
    return (i < key.size() && i > 1 && key[i - 1] == '_');
}

InteractionState actionKeyToState(const std::string& key) {
    if (key == "pat1" || key == "pat") return InteractionState::Pat1;
    if (key == "pat2") return InteractionState::Pat2;
    if (key == "cheek") return InteractionState::Cheek;
    if (key == "look") return InteractionState::Look;
    return InteractionState::None;
}

HitboxBounds resolveNormalizedBounds(const std::string& actionKey, const CharacterConfig& cfg, bool hasBone) {
    if (actionKey == "pat1" || actionKey == "pat") {
        if (cfg.pat1Bounds.valid) return cfg.pat1Bounds;
        if (hasBone) return {true, 0.06f, 0.05f, 0.0f, 0.0f, 0.0f};
    } else if (actionKey == "pat2") {
        if (cfg.pat2Bounds.valid) return cfg.pat2Bounds;
        if (hasBone) return {true, 0.06f, 0.05f, 0.0f, 0.0f, 0.0f};
    } else if (actionKey == "talk") {
        if (cfg.talkBounds.valid) return cfg.talkBounds;
        if (hasBone) return {true, 0.06f, 0.08f, 0.0f, 0.06f, 0.0f};
    } else if (actionKey == "talk2") {
        if (cfg.talk2Bounds.valid) return cfg.talk2Bounds;
        if (hasBone) return {true, 0.06f, 0.08f, 0.0f, 0.06f, 0.0f};
    } else if (actionKey == "cheek") {
        if (cfg.cheekBounds.valid) return cfg.cheekBounds;
        if (hasBone) return {true, 0.05f, 0.05f, 0.0f, 0.0f, 0.0f};
    } else if (actionKey == "look") {
        if (cfg.lookBounds.valid) return cfg.lookBounds;
    }
    return {};
}

// Colors matching HITBOX_STYLE_MAP in js/spineUtils.js (ImU32 ABGR packed)
void hitboxStyleForKey(const std::string& key, const char*& outLabel, uint32_t& outRgba) {
    if (key == "pat1" || key == "pat") {
        outLabel = "PAT 1";
        outRgba = 0x7300FF00u; // rgba(0, 255, 0, 0.45)
    } else if (key == "pat2") {
        outLabel = "PAT 2";
        outRgba = 0x738CDC00u; // rgba(0, 220, 140, 0.45)
    } else if (key == "talk" || key == "talk2") {
        outLabel = "TALK";
        outRgba = 0x730000FFu; // rgba(255, 0, 0, 0.45)
    } else if (key == "cheek") {
        outLabel = "CHEEK";
        outRgba = 0x7300FFFFu; // rgba(255, 255, 0, 0.45)
    } else if (key == "look") {
        outLabel = "LOOK";
        outRgba = 0x4DFFFFFFu; // rgba(255, 255, 255, 0.30)
    } else {
        outLabel = key.c_str();
        outRgba = 0x730000FFu;
    }
}

std::string stripFileExt(const std::string& name) {
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot == 0) return name;
    return name.substr(0, dot);
}

std::string replaceWavWithOgg(std::string s) {
    const std::string lower = toLowerAscii(s);
    if (lower.size() >= 4 && lower.ends_with(".wav")) {
        s.replace(s.size() - 4, 4, ".ogg");
    }
    return s;
}

fs::path findVoiceFileOnDisk(const std::string& rawFileName,
                             const CharacterConfig& cfg,
                             const std::vector<fs::path>& searchDirs) {
    if (rawFileName.empty()) return {};
    std::string resolved = rawFileName;
    if (auto it = cfg.audioPathRedirect.find(rawFileName); it != cfg.audioPathRedirect.end()) {
        resolved = it->second;
    }
    const std::string lower = toLowerAscii(resolved);
    const std::string stem = stripFileExt(lower);
    const size_t dot = lower.rfind('.');
    const std::string ext = (dot != std::string::npos) ? lower.substr(dot) : "";

    std::vector<std::string> candidates = {lower};
    std::string altStem;
    if (stripTrailingPart1(stem, altStem)) {
        candidates.push_back(altStem + ext);
    } else if (endsWithUnderscoreDigits(stem)) {
        candidates.push_back(stem + "_1" + ext);
    }

    std::error_code ec;
    for (const auto& dir : searchDirs) {
        if (dir.empty()) continue;
        for (const auto& c : candidates) {
            fs::path p = dir / utf8ToPath(c);
            if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) return p;
        }
    }
    return {};
}

} // namespace

std::string SubtitleDisplayLine::visibleText() const {
    if (visibleCodepoints == 0) return {};
    size_t cp = 0;
    size_t i = 0;
    while (i < full.size()) {
        if ((static_cast<unsigned char>(full[i]) & 0xC0) != 0x80) {
            if (cp == visibleCodepoints) break;
            ++cp;
        }
        ++i;
    }
    return full.substr(0, i);
}

bool TouchPhysics::checkInBounds(float x, float y, float px, float py,
                                 float halfW, float halfH, float offsetX, float offsetY, float angle) {
    const float translatedX = x - px - offsetX;
    const float translatedY = y - py - offsetY;
    if (angle != 0.0f) {
        const float c = std::cos(-angle);
        const float s = std::sin(-angle);
        const float rotatedX = translatedX * c - translatedY * s;
        const float rotatedY = translatedX * s + translatedY * c;
        return std::abs(rotatedX) < halfW && std::abs(rotatedY) < halfH;
    }
    return std::abs(translatedX) < halfW && std::abs(translatedY) < halfH;
}

void TouchPhysics::worldDeltaToLocal(spine::Bone* bone, float wdx, float wdy,
                                     spine::Skeleton* skeleton, float& outLdx, float& outLdy) {
    spine::Bone* p = bone ? bone->getParent() : nullptr;
    if (p) {
        const float det = p->getA() * p->getD() - p->getB() * p->getC();
        if (std::abs(det) >= 1e-6f) {
            outLdx = (p->getD() * wdx - p->getB() * wdy) / det;
            outLdy = (-p->getC() * wdx + p->getA() * wdy) / det;
            return;
        }
    }
    const float sx = (skeleton && skeleton->getScaleX() != 0.0f) ? skeleton->getScaleX() : 1.0f;
    const float sy = (skeleton && skeleton->getScaleY() != 0.0f) ? skeleton->getScaleY() : 1.0f;
    outLdx = wdx / sx;
    outLdy = wdy / sy;
}

void TouchPhysics::localDeltaToWorld(spine::Bone* bone, float ldx, float ldy,
                                     spine::Skeleton* skeleton, float& outWdx, float& outWdy) {
    spine::Bone* p = bone ? bone->getParent() : nullptr;
    if (p) {
        const float det = p->getA() * p->getD() - p->getB() * p->getC();
        if (std::abs(det) >= 1e-6f) {
            outWdx = p->getA() * ldx + p->getB() * ldy;
            outWdy = p->getC() * ldx + p->getD() * ldy;
            return;
        }
    }
    const float sx = (skeleton && skeleton->getScaleX() != 0.0f) ? skeleton->getScaleX() : 1.0f;
    const float sy = (skeleton && skeleton->getScaleY() != 0.0f) ? skeleton->getScaleY() : 1.0f;
    outWdx = ldx * sx;
    outWdy = ldy * sy;
}

std::string TouchPhysics::formatSubtitleLine(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n') {
            out.push_back('\n');
            ++i;
        } else if (text[i] == '\r') {
            out.push_back('\n');
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
        } else {
            out.push_back(text[i]);
        }
    }
    auto isWs = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; };
    size_t start = 0;
    while (start < out.size() && isWs(static_cast<unsigned char>(out[start]))) ++start;
    size_t end = out.size();
    while (end > start && isWs(static_cast<unsigned char>(out[end - 1]))) --end;
    out = out.substr(start, end - start);

    // Strip leading em-dash (UTF-8 E2 80 94) or ASCII '-' plus trailing whitespace
    if (out.size() >= 3 &&
        static_cast<unsigned char>(out[0]) == 0xE2 &&
        static_cast<unsigned char>(out[1]) == 0x80 &&
        static_cast<unsigned char>(out[2]) == 0x94) {
        size_t pos = 3;
        while (pos < out.size() && isWs(static_cast<unsigned char>(out[pos]))) ++pos;
        out.erase(0, pos);
    } else if (!out.empty() && out[0] == '-') {
        size_t pos = 1;
        while (pos < out.size() && isWs(static_cast<unsigned char>(out[pos]))) ++pos;
        out.erase(0, pos);
    }
    return out;
}

void TouchPhysics::resetTouchState() {
    m_isDragging = false;
    clearAppliedTouchOffset();
    m_activeState = InteractionState::None;
    m_activeActionKey.clear();
    m_activeBone = nullptr;
    m_releasing = false;
    m_releaseActionKey.clear();
    m_releaseBone = nullptr;
    m_releaseDx = m_releaseDy = m_releaseVx = m_releaseVy = 0.0f;
    m_smoothBone = nullptr;
    m_smoothDx = 0.0f;
    m_smoothDy = 0.0f;
}

bool TouchPhysics::validateBoundSkeleton(const SpineCharacter& character) {
    if (!character.isLoaded() || character.skeleton() != m_boundSkeleton) {
        m_appliedOffsets.clear();
        m_activeBone = nullptr;
        m_smoothBone = nullptr;
        m_releaseBone = nullptr;
        m_isDragging = false;
        m_releasing = false;
        m_activeState = InteractionState::None;
        m_activeActionKey.clear();
        m_releaseActionKey.clear();
        m_smoothDx = 0.0f;
        m_smoothDy = 0.0f;
        m_releaseDx = 0.0f;
        m_releaseDy = 0.0f;
        m_releaseVx = 0.0f;
        m_releaseVy = 0.0f;
        return false;
    }
    return true;
}

void TouchPhysics::reset() {
    m_boundSkeleton = nullptr;
    m_appliedOffsets.clear();
    m_activeBone = nullptr;
    m_smoothBone = nullptr;
    m_releaseBone = nullptr;
    resetTouchState();
    m_voiceMap.clear();
    m_disableTouchEvent = m_editMode;
    m_currentTalkAnim.clear();
    m_talkSessionCounter = 0;
    m_subClockSec = 0.0f;
    clearSubtitles();
}

void TouchPhysics::bindCharacter(const SpineCharacter& character) {
    m_boundSkeleton = nullptr;
    m_appliedOffsets.clear();
    m_activeBone = nullptr;
    m_smoothBone = nullptr;
    m_releaseBone = nullptr;
    resetTouchState();
    m_voiceMap.clear();
    m_disableTouchEvent = m_editMode;
    m_currentTalkAnim.clear();
    clearSubtitles();

    if (!character.isLoaded()) return;
    m_boundSkeleton = character.skeleton();
    const auto& cfg = character.config();
    const std::string voiceSub = !cfg.voiceRedirect.empty() ? cfg.voiceRedirect : cfg.resourceId;
    const fs::path flatDir = cfg.rootDir / "voice";
    const fs::path legacyDir = voiceSub.empty() ? fs::path{} : (cfg.rootDir / "voice" / "jp" / utf8ToPath(voiceSub));
    const std::vector<fs::path> searchDirs = {flatDir, legacyDir};

    std::unordered_map<std::string, VoiceResolveResult> byStem;

    // 1. Register entries from subtitles.json
    for (const auto& item : cfg.subtitles) {
        if (item.file.empty()) continue;
        const std::string fileLower = toLowerAscii(item.file);
        const std::string stem = stripFileExt(fileLower);
        if (byStem.contains(stem)) continue;

        VoiceResolveResult vr;
        vr.foundKey = true;
        vr.canonicalFileName = fileLower;
        if (!item.audioPath.empty()) {
            vr.audioPath = item.audioPath;
            vr.foundAudio = true;
        } else {
            fs::path found = findVoiceFileOnDisk(fileLower, cfg, searchDirs);
            if (!found.empty()) {
                vr.audioPath = std::move(found);
                vr.foundAudio = true;
            }
        }
        byStem[stem] = vr;
        m_voiceMap[stem] = vr;
        m_voiceMap[fileLower] = vr;
    }

    // 2. Register Spine skeleton events with audioPath (exact CharacterObject.js _audioInit)
    if (spine::Skeleton* skel = character.skeleton()) {
        if (spine::SkeletonData* sd = skel->getData()) {
            auto& events = sd->getEvents();
            for (size_t i = 0; i < events.size(); ++i) {
                spine::EventData* ed = events[i];
                if (!ed) continue;
                const char* rawAudioPath = ed->getAudioPath().buffer();
                if (!rawAudioPath || !*rawAudioPath) continue;

                std::string ap(rawAudioPath);
                const size_t slash = ap.find_last_of("/\\");
                std::string fileName = (slash != std::string::npos) ? ap.substr(slash + 1) : ap;
                fileName = toLowerAscii(replaceWavWithOgg(std::move(fileName)));
                const std::string stem = stripFileExt(fileName);

                VoiceResolveResult vr;
                std::string altStem;
                if (auto it = byStem.find(stem); it != byStem.end()) {
                    vr = it->second;
                } else if (stripTrailingPart1(stem, altStem) && byStem.contains(altStem)) {
                    vr = byStem[altStem];
                } else if (endsWithUnderscoreDigits(stem) && byStem.contains(stem + "_1")) {
                    vr = byStem[stem + "_1"];
                } else {
                    vr.foundKey = true;
                    vr.canonicalFileName = fileName;
                    fs::path found = findVoiceFileOnDisk(fileName, cfg, searchDirs);
                    if (!found.empty()) {
                        vr.audioPath = std::move(found);
                        vr.foundAudio = true;
                    }
                    byStem[stem] = vr;
                }

                const char* rawEvName = ed->getName().buffer();
                if (!rawEvName || !*rawEvName) continue;
                std::string evName(rawEvName);
                const size_t evSlash = evName.rfind('/');
                const std::string shortName = (evSlash != std::string::npos && evSlash > 0)
                                                  ? evName.substr(evSlash + 1)
                                                  : evName;
                std::string mapped = shortName;
                if (auto it = cfg.audioNameRedirect.find(shortName); it != cfg.audioNameRedirect.end()) {
                    mapped = it->second;
                }
                m_voiceMap[toLowerAscii(mapped)] = vr;
                if (!m_voiceMap.contains(stem)) m_voiceMap[stem] = vr;
            }
        }
    }

    // 3. Fallback scan of audio files present on disk
    std::error_code ec;
    for (const auto& dir : searchDirs) {
        if (dir.empty() || !fs::exists(dir, ec)) continue;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            const std::string ext = toLowerAscii(pathToUtf8(entry.path().extension()));
            if (ext != ".ogg" && ext != ".wav") continue;
            const std::string fileLower = toLowerAscii(pathToUtf8(entry.path().filename()));
            const std::string stem = stripFileExt(fileLower);
            if (!m_voiceMap.contains(stem)) {
                VoiceResolveResult vr;
                vr.foundKey = true;
                vr.foundAudio = true;
                vr.audioPath = entry.path();
                vr.canonicalFileName = fileLower;
                m_voiceMap[stem] = vr;
                m_voiceMap[fileLower] = vr;
            }
        }
    }
}

VoiceResolveResult TouchPhysics::resolveVoice(const std::string& name) const {
    if (name.empty()) return {};
    const std::string key = toLowerAscii(name);
    if (auto it = m_voiceMap.find(key); it != m_voiceMap.end()) return it->second;

    const std::string stem = stripFileExt(key);
    if (stem != key) {
        if (auto it = m_voiceMap.find(stem); it != m_voiceMap.end()) return it->second;
    }

    std::string alt;
    if (stripTrailingPart1(stem, alt)) {
        if (auto it = m_voiceMap.find(alt); it != m_voiceMap.end()) return it->second;
    } else if (endsWithUnderscoreDigits(stem)) {
        if (auto it = m_voiceMap.find(stem + "_1"); it != m_voiceMap.end()) return it->second;
    }
    return {};
}

void TouchPhysics::setEditMode(bool editMode) {
    m_editMode = editMode;
    if (editMode) {
        m_disableTouchEvent = true;
        resetTouchState();
    } else if (m_currentTalkAnim.empty()) {
        m_disableTouchEvent = false;
    }
}

void TouchPhysics::setPaused(bool paused) {
    m_paused = paused;
}

bool TouchPhysics::isInteractionReady(const SpineCharacter& character) const {
    if (!character.isLoaded() || m_editMode || m_disableTouchEvent) return false;
    return character.isTrack0Idle();
}

void TouchPhysics::clearAppliedTouchOffset() {
    for (auto it = m_appliedOffsets.rbegin(); it != m_appliedOffsets.rend(); ++it) {
        if (it->bone) {
            it->bone->setX(it->bone->getX() - it->dx);
            it->bone->setY(it->bone->getY() - it->dy);
        }
    }
    m_appliedOffsets.clear();
}

void TouchPhysics::clearAppliedTouchOffset(const SpineCharacter& character) {
    if (!validateBoundSkeleton(character)) return;
    clearAppliedTouchOffset();
}

void TouchPhysics::applyPat2FollowBones(SpineCharacter& character, spine::Bone* bone, float dx, float dy) {
    const auto& cfg = character.config();
    if (!cfg.hasPat2Physics || cfg.pat2Physics.followBones.empty() || !bone) return;
    if (!std::isfinite(dx) || !std::isfinite(dy)) return;
    spine::Skeleton* skel = character.skeleton();
    if (!skel) return;

    const auto& patterns = cfg.pat2Physics.followBones;
    auto& bones = skel->getBones();

    std::vector<spine::Bone*> targets;
    std::unordered_set<spine::Bone*> matched;
    matched.insert(bone);

    for (size_t i = 0; i < bones.size(); ++i) {
        spine::Bone* fb = bones[i];
        if (!fb || fb == bone) continue;
        const char* rawName = fb->getData().getName().buffer();
        if (!rawName) continue;
        const std::string name(rawName);
        for (const auto& pat : patterns) {
            if (matchBonePattern(name, pat)) {
                targets.push_back(fb);
                matched.insert(fb);
                break;
            }
        }
    }
    if (targets.empty()) return;

    float fwdx = 0.0f, fwdy = 0.0f;
    localDeltaToWorld(bone, dx, dy, skel, fwdx, fwdy);
    if (!std::isfinite(fwdx) || !std::isfinite(fwdy)) return;

    for (spine::Bone* fb : targets) {
        spine::Bone* ancestor = fb->getParent();
        bool hasMatchedAncestor = false;
        int depth = 0;
        while (ancestor && depth++ < 128) {
            if (matched.contains(ancestor)) {
                hasMatchedAncestor = true;
                break;
            }
            ancestor = ancestor->getParent();
        }
        if (hasMatchedAncestor) continue;

        float fdx = 0.0f, fdy = 0.0f;
        worldDeltaToLocal(fb, fwdx, fwdy, skel, fdx, fdy);
        if (!std::isfinite(fdx) || !std::isfinite(fdy)) continue;
        fb->setX(fb->getX() + fdx);
        fb->setY(fb->getY() + fdy);
        m_appliedOffsets.push_back({fb, fdx, fdy});
    }
}

void TouchPhysics::setBonePosition(float pointX, float pointY, SpineCharacter& character, AudioEngine& audio) {
    if (!isInteractionReady(character)) return;

    if (m_activeBone != nullptr) {
        m_pointerX = pointX;
        m_pointerY = pointY;
        return;
    }

    const auto& cfg = character.config();
    const auto& boneMap = character.touchBoneMap();
    const float vpW = std::max(1.0f, character.viewportWidth());
    const float vpH = std::max(1.0f, character.viewportHeight());
    bool matchedOtherHitbox = false;

    for (const auto& actionKey : cfg.boneOrder) {
        if (actionKey == "look") continue;
        auto it = boneMap.find(actionKey);
        if (it == boneMap.end()) continue;
        const auto& anchor = it->second;
        const HitboxBounds nb = resolveNormalizedBounds(actionKey, cfg, anchor.bone != nullptr);
        if (!nb.valid) continue;

        const float hw = nb.halfW * vpW;
        const float hh = nb.halfH * vpH;
        const float ox = nb.offsetX * vpW;
        const float oy = nb.offsetY * vpH;

        if (checkInBounds(pointX, pointY, anchor.screenX, anchor.screenY, hw, hh, ox, oy, nb.angle)) {
            character.stopIdleR();
            if (actionKey == "talk" || actionKey == "talk2") {
                m_isDragging = false;
                m_disableTouchEvent = true;
                triggerTalk(character, audio);
            } else {
                spine::Bone* targetBone = anchor.controlBone ? anchor.controlBone : anchor.bone;
                if (!targetBone) continue;
                const bool isPat2Follow = (actionKey == "pat2" && cfg.hasPat2Physics && cfg.pat2Physics.mode == "follow");
                const bool hasFiniteAnchor = std::isfinite(anchor.screenX) && std::isfinite(anchor.screenY);
                m_anchorX = (isPat2Follow && hasFiniteAnchor) ? anchor.screenX : pointX;
                m_anchorY = (isPat2Follow && hasFiniteAnchor) ? anchor.screenY : pointY;
                m_pointerX = pointX;
                m_pointerY = pointY;
                m_activeBone = targetBone;
                m_activeActionKey = actionKey;
                m_activeState = actionKeyToState(actionKey);
                character.spineAnimationControl(actionKey, "main");
            }
            matchedOtherHitbox = true;
            break;
        }
    }

    if (!matchedOtherHitbox) {
        if (auto it = boneMap.find("look"); it != boneMap.end()) {
            const auto& anchor = it->second;
            spine::Bone* targetBone = anchor.controlBone ? anchor.controlBone : anchor.bone;
            if (!targetBone) return;
            const bool hasFiniteAnchor = std::isfinite(anchor.screenX) && std::isfinite(anchor.screenY);
            character.stopIdleR();
            m_anchorX = hasFiniteAnchor ? anchor.screenX : pointX;
            m_anchorY = hasFiniteAnchor ? anchor.screenY : pointY;
            m_pointerX = pointX;
            m_pointerY = pointY;
            m_activeBone = targetBone;
            m_activeActionKey = "look";
            m_activeState = InteractionState::Look;
            character.spineAnimationControl("look", "main");
        }
    }
}

void TouchPhysics::onPointerDown(float screenX, float screenY, SpineCharacter& character, AudioEngine& audio) {
    if (!validateBoundSkeleton(character)) return;
    if (!std::isfinite(screenX) || !std::isfinite(screenY)) return;
    if (!isInteractionReady(character)) return;
    if (m_activeBone != nullptr) {
        onPointerUp(character);
        if (!isInteractionReady(character)) return;
    }
    m_releasing = false;
    m_isDragging = true;
    setBonePosition(screenX, screenY, character, audio);
}

void TouchPhysics::onPointerMove(float screenX, float screenY, SpineCharacter& character, AudioEngine& audio) {
    if (!validateBoundSkeleton(character)) return;
    if (!std::isfinite(screenX) || !std::isfinite(screenY)) return;
    if (m_isDragging) {
        setBonePosition(screenX, screenY, character, audio);
    }
}

void TouchPhysics::onPointerUp(SpineCharacter& character) {
    if (!validateBoundSkeleton(character)) return;
    m_isDragging = false;
    if (m_activeBone != nullptr) {
        float dx = 0.0f;
        float dy = 0.0f;
        bool foundPrimary = false;
        for (const auto& entry : m_appliedOffsets) {
            if (entry.bone == m_activeBone) {
                dx = entry.dx;
                dy = entry.dy;
                foundPrimary = true;
                break;
            }
        }
        if (!foundPrimary && m_smoothBone == m_activeBone) {
            dx = m_smoothDx;
            dy = m_smoothDy;
        }

        const std::string actionKey = m_activeActionKey;
        if (std::hypot(dx, dy) >= 0.1f) {
            m_releasing = true;
            m_releaseBone = m_activeBone;
            m_releaseDx = dx;
            m_releaseDy = dy;
            m_releaseVx = 0.0f;
            m_releaseVy = 0.0f;
            m_releaseActionKey = actionKey;
        } else {
            m_releasing = false;
            m_releaseBone = nullptr;
            m_smoothBone = nullptr;
            m_smoothDx = 0.0f;
            m_smoothDy = 0.0f;
        }

        m_activeBone = nullptr;
        m_activeActionKey.clear();
        m_activeState = InteractionState::None;

        character.spineAnimationControl(actionKey, "after");
        character.startIdleRTimer();
    }
}

void TouchPhysics::stepSpring(float dtSeconds, SpineCharacter& character) {
    if (!validateBoundSkeleton(character)) return;
    const float safeDelta = std::isfinite(dtSeconds) ? std::max(0.0f, dtSeconds) : 0.0f;
    const float vpW = std::max(1.0f, character.viewportWidth());
    const float vpH = std::max(1.0f, character.viewportHeight());
    const auto& cfg = character.config();
    spine::Skeleton* skel = character.skeleton();

    if (m_activeBone != nullptr) {
        m_releasing = false;
        spine::Bone* bone = m_activeBone;
        float targetDx = 0.0f;
        float targetDy = 0.0f;

        if (m_activeActionKey == "cheek") {
            const float sdx = m_pointerX - m_anchorX;
            const float sdy = m_pointerY - m_anchorY;
            const SpineLayer* student = character.studentLayer();
            const float scale = (student && student->cssScale > 0.0f) ? student->cssScale : 1.0f;
            float wdx = sdx / scale;
            float wdy = -sdy / scale;

            spine::Bone* centerBone = bone->getParent();
            if (auto it = character.touchBoneMap().find("look"); it != character.touchBoneMap().end() && it->second.bone) {
                centerBone = it->second.bone;
            }
            const float ox = centerBone ? (bone->getWorldX() - centerBone->getWorldX()) : 1.0f;
            const float oy = centerBone ? (bone->getWorldY() - centerBone->getWorldY()) : 0.0f;
            const float olen = std::hypot(ox, oy);
            const float ux = (olen >= 1e-3f) ? (ox / olen) : 1.0f;
            const float uy = (olen >= 1e-3f) ? (oy / olen) : 0.0f;
            constexpr float kMaxPull = 55.0f;
            const float pull = std::clamp(wdx * ux + wdy * uy, 0.0f, kMaxPull);
            wdx = ux * pull;
            wdy = uy * pull;

            spine::Bone* p = bone->getParent();
            const float det = p ? (p->getA() * p->getD() - p->getB() * p->getC()) : 0.0f;
            if (p && std::abs(det) >= 1e-6f) {
                targetDx = (p->getD() * wdx - p->getB() * wdy) / det;
                targetDy = (-p->getC() * wdx + p->getA() * wdy) / det;
            } else {
                targetDx = wdx;
                targetDy = wdy;
            }
        } else if (m_activeActionKey == "look") {
            const auto& lc = cfg.lookClamp;
            const float wdx = std::clamp(((m_pointerX - m_anchorX) * lc.scaleX) / vpW, -lc.maxX, lc.maxX);
            const float wdy = std::clamp((-(m_pointerY - m_anchorY) * lc.scaleY) / vpH, -lc.maxY, lc.maxY);
            worldDeltaToLocal(bone, wdx, wdy, skel, targetDx, targetDy);
        } else if (m_activeActionKey == "pat2" && cfg.hasPat2Physics) {
            const auto& p2 = cfg.pat2Physics;
            if (p2.mode == "follow") {
                const float wdx = std::clamp(((m_pointerX - m_anchorX) * p2.scaleX) / vpW, -p2.maxX, p2.maxX);
                const float wdy = std::clamp((-(m_pointerY - m_anchorY) * p2.scaleY) / vpH, -p2.maxY, p2.maxY);
                worldDeltaToLocal(bone, wdx, wdy, skel, targetDx, targetDy);
            } else {
                targetDy = -std::clamp(((m_pointerX - m_anchorX) * p2.scaleX) / vpW, -p2.maxX, p2.maxX);
                targetDx = -std::clamp(((m_pointerY - m_anchorY) * p2.scaleY) / vpH, -p2.maxY, p2.maxY);
            }
        } else if ((m_activeActionKey == "pat1" || m_activeActionKey == "pat") && cfg.hasPat1Physics) {
            const auto& p1 = cfg.pat1Physics;
            if (p1.mode == "axis") {
                targetDy = -std::clamp(((m_pointerX - m_anchorX) * p1.scaleX) / vpW, p1.minX, p1.maxX);
                targetDx = -std::clamp(((m_pointerY - m_anchorY) * p1.scaleY) / vpH, p1.minY, p1.maxY);
            } else {
                const float wdx = std::clamp(((m_pointerX - m_anchorX) * p1.scaleX) / vpW, p1.minX, p1.maxX);
                const float wdy = std::clamp((-(m_pointerY - m_anchorY) * p1.scaleY) / vpH, p1.minY, p1.maxY);
                worldDeltaToLocal(bone, wdx, wdy, skel, targetDx, targetDy);
            }
        } else {
            const float wdx = std::clamp(((m_pointerX - m_anchorX) * 320.0f) / vpW, -160.0f, 160.0f);
            const float wdy = std::clamp((-(m_pointerY - m_anchorY) * 200.0f) / vpH, -120.0f, 120.0f);
            worldDeltaToLocal(bone, wdx, wdy, skel, targetDx, targetDy);
        }

        if (!std::isfinite(targetDx)) targetDx = 0.0f;
        if (!std::isfinite(targetDy)) targetDy = 0.0f;

        const float prevDx = (m_smoothBone == bone) ? m_smoothDx : 0.0f;
        const float prevDy = (m_smoothBone == bone) ? m_smoothDy : 0.0f;
        const float alpha = 1.0f - std::exp(-14.0f * safeDelta);
        const float dx = prevDx + (targetDx - prevDx) * alpha;
        const float dy = prevDy + (targetDy - prevDy) * alpha;

        if (std::isfinite(dx) && std::isfinite(dy)) {
            bone->setX(bone->getX() + dx);
            bone->setY(bone->getY() + dy);
            m_appliedOffsets.push_back({bone, dx, dy});

            if (m_activeActionKey == "pat2") {
                applyPat2FollowBones(character, bone, dx, dy);
            }
            m_smoothBone = bone;
            m_smoothDx = dx;
            m_smoothDy = dy;
        }
    } else if (m_releasing && m_releaseBone) {
        if (!std::isfinite(m_releaseDx) || !std::isfinite(m_releaseDy) ||
            !std::isfinite(m_releaseVx) || !std::isfinite(m_releaseVy)) {
            m_releaseDx = m_releaseDy = m_releaseVx = m_releaseVy = 0.0f;
        }
        bool done = false;
        if (m_releaseActionKey == "cheek") {
            const float dt = std::min(safeDelta, 0.05f);
            constexpr float kStiffness = 220.0f;
            constexpr float kDamping = 14.0f;
            const float ax = -kStiffness * m_releaseDx - kDamping * m_releaseVx;
            const float ay = -kStiffness * m_releaseDy - kDamping * m_releaseVy;
            m_releaseVx += ax * dt;
            m_releaseVy += ay * dt;
            m_releaseDx += m_releaseVx * dt;
            m_releaseDy += m_releaseVy * dt;
            done = (std::hypot(m_releaseDx, m_releaseDy) < 0.15f &&
                    std::hypot(m_releaseVx, m_releaseVy) < 1.0f);
        } else {
            const float factor = std::exp(-12.0f * safeDelta);
            m_releaseDx *= factor;
            m_releaseDy *= factor;
            done = (std::hypot(m_releaseDx, m_releaseDy) < 0.1f);
        }

        if (done) {
            m_releasing = false;
            m_releaseBone = nullptr;
            m_releaseActionKey.clear();
            m_smoothBone = nullptr;
            m_smoothDx = 0.0f;
            m_smoothDy = 0.0f;
        } else {
            m_releaseBone->setX(m_releaseBone->getX() + m_releaseDx);
            m_releaseBone->setY(m_releaseBone->getY() + m_releaseDy);
            m_appliedOffsets.push_back({m_releaseBone, m_releaseDx, m_releaseDy});
            if (m_releaseActionKey == "pat2") {
                applyPat2FollowBones(character, m_releaseBone, m_releaseDx, m_releaseDy);
            }
            m_smoothBone = m_releaseBone;
            m_smoothDx = m_releaseDx;
            m_smoothDy = m_releaseDy;
        }
    }
}

void TouchPhysics::clearSubtitles() {
    m_displayedLines.clear();
    m_subSession = {};
    m_isTyping = false;
    m_typeAccumSec = 0.0f;
    m_typingElapsedMs = 0.0f;
    m_activeAudioDurationMs = 0.0f;
    m_hideTimerArmed = false;
    m_hideTimerRemainingSec = 0.0f;
    m_hideTimerSessionId = 0;
    m_subFadingOut = false;
    m_subPinned = false;
    m_subtitleAlpha = 0.0f;
}

void TouchPhysics::previewSubtitle(const std::string& text, const std::string& prevText, bool pin) {
    const std::string mainLine = formatSubtitleLine(text);
    const std::string firstLine = formatSubtitleLine(prevText);
    if (mainLine.empty() && firstLine.empty()) {
        clearSubtitles();
        return;
    }
    m_isTyping = false;
    m_typeAccumSec = 0.0f;
    m_typingElapsedMs = 0.0f;
    m_hideTimerArmed = false;
    m_hideTimerRemainingSec = 0.0f;
    m_hideTimerSessionId = 0;
    m_subSession = {};
    m_subPinned = pin;
    m_subFadingOut = false;
    m_subtitleAlpha = 1.0f;

    m_displayedLines.clear();
    if (!firstLine.empty() && !mainLine.empty()) {
        m_displayedLines.push_back({firstLine, utf8CountCodepoints(firstLine)});
        m_displayedLines.push_back({mainLine, utf8CountCodepoints(mainLine)});
    } else {
        const std::string single = !mainLine.empty() ? mainLine : firstLine;
        m_displayedLines.push_back({single, utf8CountCodepoints(single)});
    }

    if (!pin) {
        m_hideTimerArmed = true;
        m_hideTimerRemainingSec = 4.8f;
        m_hideTimerSessionId = 0;
    }
}

void TouchPhysics::setSubtitlePinned(bool pin) {
    m_subPinned = pin;
    if (m_subPinned && !m_displayedLines.empty()) {
        m_hideTimerArmed = false;
        m_hideTimerRemainingSec = 0.0f;
        m_subFadingOut = false;
        m_subtitleAlpha = 1.0f;
    } else if (!m_subPinned && !m_displayedLines.empty() && !m_isTyping && !m_hideTimerArmed) {
        m_hideTimerArmed = true;
        m_hideTimerRemainingSec = 4.8f;
        m_hideTimerSessionId = 0;
    }
}

void TouchPhysics::beginSubtitleSession(uint64_t sessionId, const std::string& animName) {
    m_subSession = {};
    m_subSession.sessionId = sessionId;
    m_subSession.animName = normalizeAnimKey(animName);
    m_subSession.lastTriggerAtSec = -100.0f;
}

void TouchPhysics::endSubtitleSession(float hideDelaySec) {
    m_subSession.sessionId = 0;
    if (!m_displayedLines.empty() && !m_hideTimerArmed && !m_isTyping && !m_subFadingOut) {
        m_hideTimerArmed = true;
        m_hideTimerRemainingSec = std::max(0.0f, hideDelaySec);
        m_hideTimerSessionId = 0;
    }
}

const SubtitleLine* TouchPhysics::findSubtitleEntry(const std::vector<SubtitleLine>& subs,
                                                    const std::string& animName,
                                                    const std::string& fileName) const {
    const std::string normAnim = normalizeAnimKey(animName);
    const std::string normFile = toLowerAscii(fileName);

    if (!normAnim.empty() && !normFile.empty()) {
        for (const auto& item : subs) {
            if (normalizeAnimKey(item.anim) == normAnim && toLowerAscii(item.file) == normFile) {
                return &item;
            }
        }
    }

    if (!normFile.empty()) {
        for (const auto& item : subs) {
            if (toLowerAscii(item.file) == normFile) {
                return &item;
            }
        }
    }

    if (!normAnim.empty()) {
        const SubtitleLine* found = nullptr;
        int matchCount = 0;
        for (const auto& item : subs) {
            if (normalizeAnimKey(item.anim) == normAnim) {
                found = &item;
                ++matchCount;
                if (matchCount > 1) return nullptr;
            }
        }
        if (matchCount == 1) return found;
    }

    return nullptr;
}

void TouchPhysics::showSubtitle(const SubtitleLine& entry,
                                uint64_t sessionId,
                                const std::string& animName,
                                const std::string& fileName,
                                float audioDurationMs) {
    const std::string formattedText = formatSubtitleLine(entry.subtitle);
    if (formattedText.empty()) {
        clearSubtitles();
        return;
    }

    const std::string normAnim = normalizeAnimKey(animName.empty() ? entry.anim : animName);
    const std::string normFile = toLowerAscii(fileName.empty() ? entry.file : fileName);
    const float speedMs = std::clamp(entry.charSpeedMs > 0.0f ? entry.charSpeedMs : 28.0f, 10.0f, 120.0f);

    if (!normFile.empty() &&
        m_subSession.sessionId == sessionId &&
        m_subSession.lastFile == normFile &&
        (m_subClockSec - m_subSession.lastTriggerAtSec) < 0.5f) {
        return;
    }

    const bool isDifferentSession = (sessionId != m_subSession.sessionId);
    const bool isNewTalkAnim = !normAnim.empty() && !m_subSession.animName.empty() && normAnim != m_subSession.animName;
    const bool isSameSession = !isDifferentSession && !isNewTalkAnim;

    if (isSameSession &&
        m_subSession.linesHistory.size() == 1 &&
        m_subSession.linesHistory[0] == formattedText &&
        !entry.append) {
        return;
    }

    const bool canAppend = !entry.reset &&
                           isSameSession &&
                           m_subSession.linesHistory.size() == 1 &&
                           (entry.append || !normFile.empty() || !normAnim.empty());

    // Clear previous typewriter/hold timers while keeping fade continuity
    m_isTyping = false;
    m_typeAccumSec = 0.0f;
    m_typingElapsedMs = 0.0f;
    m_hideTimerArmed = false;
    m_hideTimerRemainingSec = 0.0f;
    m_subFadingOut = false;
    m_subPinned = false;

    if (canAppend) {
        if (!m_displayedLines.empty()) {
            m_displayedLines[0].visibleCodepoints = utf8CountCodepoints(m_displayedLines[0].full);
            if (m_displayedLines.size() == 1) {
                m_displayedLines.push_back({formattedText, 1});
            } else {
                m_displayedLines[1] = {formattedText, 1};
            }
        } else {
            const std::string line1 = m_subSession.linesHistory[0];
            m_displayedLines.clear();
            m_displayedLines.push_back({line1, utf8CountCodepoints(line1)});
            m_displayedLines.push_back({formattedText, 1});
        }
        const std::string line1Full = m_displayedLines[0].full;
        m_subSession.sessionId = sessionId;
        if (!normAnim.empty()) m_subSession.animName = normAnim;
        if (!normFile.empty()) m_subSession.lastFile = normFile;
        m_subSession.lastTriggerAtSec = m_subClockSec;
        m_subSession.linesHistory = {line1Full, formattedText};
    } else {
        m_displayedLines.clear();
        m_displayedLines.push_back({formattedText, 1});
        m_subSession.sessionId = sessionId;
        m_subSession.animName = normAnim;
        m_subSession.lastFile = normFile;
        m_subSession.lastTriggerAtSec = m_subClockSec;
        m_subSession.linesHistory = {formattedText};
    }

    m_activeAudioDurationMs = (std::isfinite(audioDurationMs) && audioDurationMs > 0.0f) ? audioDurationMs : 0.0f;
    m_charSpeedSec = speedMs * 0.001f;
    m_hideTimerSessionId = sessionId;

    const size_t totalCp = utf8CountCodepoints(formattedText);
    if (totalCp <= 1) {
        m_isTyping = false;
        m_hideTimerArmed = true;
        m_hideTimerRemainingSec = (m_activeAudioDurationMs > 0.0f)
                                      ? std::max(1.5f, (m_activeAudioDurationMs + 800.0f) * 0.001f)
                                      : 4.8f;
    } else {
        m_isTyping = true;
    }
}

void TouchPhysics::onSpineEvent(const std::string& stringValue,
                                const std::string& eventName,
                                SpineCharacter& character,
                                AudioEngine& audio) {
    if (!character.isLoaded()) return;
    const auto& cfg = character.config();

    std::string key = stringValue;
    if (key.empty() && !eventName.empty()) {
        if (resolveVoice(eventName).foundKey) {
            key = eventName;
        }
    }

    if (key.empty()) {
        if (!cfg.bgmPath.empty()) audio.playBgm(cfg.bgmPath, true);
        return;
    }

    const VoiceResolveResult vr = resolveVoice(key);
    float audioDurationMs = 0.0f;
    if (vr.foundAudio) {
        if (audio.playVoice(vr.audioPath)) {
            audioDurationMs = audio.voiceDurationMs();
        }
    }

    if (!vr.canonicalFileName.empty()) {
        if (const SubtitleLine* sub = findSubtitleEntry(cfg.subtitles, m_currentTalkAnim, vr.canonicalFileName)) {
            showSubtitle(*sub, m_talkSessionCounter, m_currentTalkAnim, vr.canonicalFileName, audioDurationMs);
        }
    }
}

bool TouchPhysics::triggerTalk(SpineCharacter& character, AudioEngine& audio) {
    (void)audio;
    if (!character.isLoaded()) return false;

    const std::string baseAnim = character.spineTalkAnimationControl();
    if (baseAnim.empty()) {
        m_currentTalkAnim.clear();
        m_disableTouchEvent = m_editMode;
        return false;
    }

    m_disableTouchEvent = true;
    m_currentTalkAnim = baseAnim;
    const uint64_t sessionId = ++m_talkSessionCounter;
    beginSubtitleSession(sessionId, baseAnim);
    if (const SubtitleLine* initialSub = findSubtitleEntry(character.config().subtitles, baseAnim, "")) {
        showSubtitle(*initialSub, sessionId, baseAnim, "", 0.0f);
    }
    return true;
}

void TouchPhysics::onTalkAnimationComplete() {
    m_disableTouchEvent = m_editMode;
    m_currentTalkAnim.clear();
    endSubtitleSession(1.8f);
}

void TouchPhysics::updateSubtitles(float dtSeconds) {
    const float dt = std::isfinite(dtSeconds) ? std::max(0.0f, dtSeconds) : 0.0f;
    if (m_paused) return;

    m_subClockSec += dt;

    if (m_subPinned && !m_displayedLines.empty()) {
        m_hideTimerArmed = false;
        m_subFadingOut = false;
        m_subtitleAlpha = 1.0f;
        return;
    }

    if (m_isTyping && !m_displayedLines.empty()) {
        SubtitleDisplayLine& back = m_displayedLines.back();
        const size_t totalCp = utf8CountCodepoints(back.full);
        m_typeAccumSec += dt;
        while (m_typeAccumSec >= m_charSpeedSec && back.visibleCodepoints < totalCp) {
            m_typeAccumSec -= m_charSpeedSec;
            m_typingElapsedMs += m_charSpeedSec * 1000.0f;
            ++back.visibleCodepoints;
        }
        if (back.visibleCodepoints >= totalCp) {
            m_isTyping = false;
            m_hideTimerArmed = true;
            m_hideTimerRemainingSec = (m_activeAudioDurationMs > 0.0f)
                                          ? std::max(1.5f, (m_activeAudioDurationMs - m_typingElapsedMs + 800.0f) * 0.001f)
                                          : 4.8f;
        }
    } else if (m_hideTimerArmed) {
        m_hideTimerRemainingSec -= dt;
        if (m_hideTimerRemainingSec <= 0.0f) {
            m_hideTimerArmed = false;
            // Keep first line alive across append gap in same Talk session (useSubtitles.js L255-261)
            const bool keepAlive = !m_currentTalkAnim.empty() ||
                                   (m_hideTimerSessionId != 0 && m_subSession.sessionId == m_hideTimerSessionId);
            if (!keepAlive) {
                m_subFadingOut = true;
            }
        }
    }

    // 0.25s smooth fade matching .vn-sub-fade transition in SpineCanvas.vue
    constexpr float kFadeRate = 4.0f;
    if (!m_displayedLines.empty() && !m_subFadingOut) {
        m_subtitleAlpha = std::min(1.0f, m_subtitleAlpha + dt * kFadeRate);
    } else if (m_subFadingOut) {
        m_subtitleAlpha = std::max(0.0f, m_subtitleAlpha - dt * kFadeRate);
        if (m_subtitleAlpha <= 0.0001f) {
            m_subtitleAlpha = 0.0f;
            m_subFadingOut = false;
            m_displayedLines.clear();
        }
    } else {
        m_subtitleAlpha = 0.0f;
    }
}

std::vector<std::string> TouchPhysics::displayedSubtitleStrings() const {
    std::vector<std::string> out;
    out.reserve(m_displayedLines.size());
    for (const auto& line : m_displayedLines) {
        std::string vis = line.visibleText();
        if (!vis.empty()) out.push_back(std::move(vis));
    }
    return out;
}

std::vector<DebugHitboxRect> TouchPhysics::getDebugHitboxes(const SpineCharacter& character) const {
    std::vector<DebugHitboxRect> out;
    if (!character.isLoaded()) return out;

    const auto& cfg = character.config();
    const auto& boneMap = character.touchBoneMap();
    const float vpW = std::max(1.0f, character.viewportWidth());
    const float vpH = std::max(1.0f, character.viewportHeight());

    for (const auto& actionKey : cfg.boneOrder) {
        if (actionKey == "look") continue;
        auto it = boneMap.find(actionKey);
        if (it == boneMap.end() || !it->second.bone) continue;
        const HitboxBounds nb = resolveNormalizedBounds(actionKey, cfg, true);
        if (!nb.valid) continue;

        const char* label = actionKey.c_str();
        uint32_t col = 0x730000FFu;
        hitboxStyleForKey(actionKey, label, col);

        DebugHitboxRect r;
        r.actionKey = actionKey;
        const char* bname = it->second.bone->getData().getName().buffer();
        r.boneName = bname ? bname : "";
        r.label = std::string(label) + " (" + r.boneName + ")";
        r.centerX = it->second.screenX + nb.offsetX * vpW;
        r.centerY = it->second.screenY + nb.offsetY * vpH;
        r.halfW = nb.halfW * vpW;
        r.halfH = nb.halfH * vpH;
        r.angle = nb.angle;
        r.rgbaColor = col;
        r.active = (m_activeActionKey == actionKey);
        out.push_back(std::move(r));
    }
    return out;
}

} // namespace ba
