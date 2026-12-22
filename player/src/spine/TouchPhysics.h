#pragma once

#include "audio/AudioEngine.h"
#include "core/CharacterConfig.h"

#include <spine/Bone.h>
#include <spine/Skeleton.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace ba {

class SpineCharacter;

enum class InteractionState {
    None,
    Look,
    Pat1,
    Pat2,
    Cheek
};

struct SubtitleDisplayLine {
    std::string full;
    size_t visibleCodepoints = 0;
    std::string visibleText() const;
};

struct DebugHitboxRect {
    std::string actionKey;
    std::string label;
    std::string boneName;
    float centerX = 0.0f;
    float centerY = 0.0f;
    float halfW = 0.0f;
    float halfH = 0.0f;
    float angle = 0.0f;
    uint32_t rgbaColor = 0x7300FF00u;
    bool active = false;
};

struct VoiceResolveResult {
    std::filesystem::path audioPath;
    std::string canonicalFileName;
    bool foundAudio = false;
    bool foundKey = false;
};

class TouchPhysics {
public:
    void reset();
    void resetTouchState();
    void bindCharacter(const SpineCharacter& character);

    void setEditMode(bool editMode);
    void setPaused(bool paused);

    bool isInteractionReady(const SpineCharacter& character) const;

    void onPointerDown(float screenX, float screenY, SpineCharacter& character, AudioEngine& audio);
    void onPointerMove(float screenX, float screenY, SpineCharacter& character, AudioEngine& audio);
    void onPointerUp(SpineCharacter& character);

    // Must be called BEFORE state->apply(*skeleton) (exact SpineCanvas.vue order)
    void clearAppliedTouchOffset();
    void clearAppliedTouchOffset(const SpineCharacter& character);
    // Must be called AFTER state->apply(*skeleton) and BEFORE skeleton->updateWorldTransform()
    void stepSpring(float dtSeconds, SpineCharacter& character);

    void onSpineEvent(const std::string& stringValue,
                      const std::string& eventName,
                      SpineCharacter& character,
                      AudioEngine& audio);
    void onTalkAnimationComplete();
    bool triggerTalk(SpineCharacter& character, AudioEngine& audio);

    void updateSubtitles(float dtSeconds);
    void clearSubtitles();
    void previewSubtitle(const std::string& text, const std::string& prevText, bool pin);
    void setSubtitlePinned(bool pin);
    bool isSubtitlePinned() const { return m_subPinned; }
    void beginSubtitleSession(uint64_t sessionId, const std::string& animName);
    void endSubtitleSession(float hideDelaySec = 1.8f);
    void showSubtitle(const SubtitleLine& entry,
                      uint64_t sessionId,
                      const std::string& animName,
                      const std::string& fileName,
                      float audioDurationMs);
    const SubtitleLine* findSubtitleEntry(const std::vector<SubtitleLine>& subs,
                                          const std::string& animName,
                                          const std::string& fileName) const;

    std::vector<DebugHitboxRect> getDebugHitboxes(const SpineCharacter& character) const;

    // Pure math helpers matching touchPhysics.js / useSubtitles.js 1:1
    static bool checkInBounds(float x, float y, float px, float py,
                              float halfW, float halfH, float offsetX, float offsetY, float angle = 0.0f);
    static void worldDeltaToLocal(spine::Bone* bone, float wdx, float wdy,
                                  spine::Skeleton* skeleton, float& outLdx, float& outLdy);
    static void localDeltaToWorld(spine::Bone* bone, float ldx, float ldy,
                                  spine::Skeleton* skeleton, float& outWdx, float& outWdy);
    static std::string formatSubtitleLine(const std::string& text);

    InteractionState activeState() const { return m_activeState; }
    const std::string& activeActionKey() const { return m_activeActionKey; }
    spine::Bone* activeBone() const { return m_activeBone; }
    bool isDragging() const { return m_isDragging; }
    bool isReleasing() const { return m_releasing; }
    bool isInteractionLocked() const { return m_disableTouchEvent; }
    const std::string& currentTalkAnim() const { return m_currentTalkAnim; }
    uint64_t talkSessionId() const { return m_talkSessionCounter; }
    float subtitleAlpha() const { return m_subtitleAlpha; }
    const std::vector<SubtitleDisplayLine>& displayedSubtitles() const { return m_displayedLines; }
    std::vector<std::string> displayedSubtitleStrings() const;
    VoiceResolveResult resolveVoice(const std::string& name) const;
    size_t appliedOffsetCount() const { return m_appliedOffsets.size(); }
    float smoothedDx() const { return m_smoothDx; }
    float smoothedDy() const { return m_smoothDy; }
    size_t voiceMapSize() const { return m_voiceMap.size(); }

private:
    struct AppliedOffset {
        spine::Bone* bone = nullptr;
        float dx = 0.0f;
        float dy = 0.0f;
    };

    struct SubtitleSession {
        uint64_t sessionId = 0;
        std::string animName;
        std::string lastFile;
        float lastTriggerAtSec = -100.0f;
        std::vector<std::string> linesHistory;
    };

    bool validateBoundSkeleton(const SpineCharacter& character);
    void setBonePosition(float pointX, float pointY, SpineCharacter& character, AudioEngine& audio);
    void applyPat2FollowBones(SpineCharacter& character, spine::Bone* bone, float dx, float dy);

    const spine::Skeleton* m_boundSkeleton = nullptr;
    bool m_editMode = false;
    bool m_paused = false;
    bool m_isDragging = false;
    bool m_disableTouchEvent = false;

    InteractionState m_activeState = InteractionState::None;
    std::string m_activeActionKey;
    spine::Bone* m_activeBone = nullptr;
    float m_anchorX = 0.0f;
    float m_anchorY = 0.0f;
    float m_pointerX = 0.0f;
    float m_pointerY = 0.0f;

    spine::Bone* m_smoothBone = nullptr;
    float m_smoothDx = 0.0f;
    float m_smoothDy = 0.0f;

    bool m_releasing = false;
    std::string m_releaseActionKey;
    spine::Bone* m_releaseBone = nullptr;
    float m_releaseDx = 0.0f;
    float m_releaseDy = 0.0f;
    float m_releaseVx = 0.0f;
    float m_releaseVy = 0.0f;

    std::vector<AppliedOffset> m_appliedOffsets;
    std::unordered_map<std::string, VoiceResolveResult> m_voiceMap;

    // Talk & Subtitle state (matching useSubtitles.js)
    uint64_t m_talkSessionCounter = 0;
    std::string m_currentTalkAnim;
    SubtitleSession m_subSession;
    std::vector<SubtitleDisplayLine> m_displayedLines;
    float m_subClockSec = 0.0f;
    bool m_isTyping = false;
    float m_charSpeedSec = 0.028f;
    float m_typeAccumSec = 0.0f;
    float m_typingElapsedMs = 0.0f;
    float m_activeAudioDurationMs = 0.0f;
    bool m_hideTimerArmed = false;
    float m_hideTimerRemainingSec = 0.0f;
    uint64_t m_hideTimerSessionId = 0;
    bool m_subFadingOut = false;
    bool m_subPinned = false;
    float m_subtitleAlpha = 0.0f;
};

} // namespace ba
