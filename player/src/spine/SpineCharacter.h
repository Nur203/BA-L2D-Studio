#pragma once

#include "core/CharacterConfig.h"
#include "spine/CameraMaskLag.h"

#include <spine/TextureLoader.h>

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace spine {
class Atlas;
class Bone;
class SkeletonData;
class Skeleton;
class Slot;
class TrackEntry;
class AnimationStateData;
class AnimationState;
class AnimationStateListenerObject;
} // namespace spine

namespace ba {

struct SkeletonBoundsRect {
    float minX = 0.0f;
    float minY = 0.0f;
    float width = 1920.0f;
    float height = 1080.0f;
};

struct ViewportCameraConfig {
    float l2dScale = 0.8f;
    float l2dOffsetX = 0.0f;
    float l2dOffsetY = 50.0f;
    bool enableParallax = false;
    float parallaxStrength = 0.0f;
};

struct SoftMaskRanges {
    bool valid = false;
    int bgMaskIdx = -1;
    int chaMaskIdx = -1;
    int bgLightStart = -1;
    int bgLightEnd = -1;
    int chaLightStart = -1;
    int chaLightEnd = -1;
    float softness = 0.35f;
};

struct SpineLayer {
    std::string name;
    bool isStudent = false;
    int zIndex = 0;
    bool visible = true;
    bool isPma = false;
    SoftMaskRanges softMask;

    std::unique_ptr<spine::Atlas> atlas;
    std::unique_ptr<spine::SkeletonData> skeletonData;
    std::unique_ptr<spine::Skeleton> skeleton;
    std::unique_ptr<spine::AnimationStateData> stateData;
    std::unique_ptr<spine::AnimationStateListenerObject> listener;
    std::unique_ptr<spine::AnimationState> state;

    SkeletonBoundsRect bounds;
    float mvp[16]{};
    float cssScale = 1.0f;
    float localCenterX = 0.0f;
    float localCenterY = 800.0f;
    float orthoWidth = 2560.0f;
    float orthoHeight = 1600.0f;
    float left = -1280.0f;
    float bottom = 0.0f;
};

struct TouchBoneAnchor {
    spine::Bone* bone = nullptr;
    spine::Bone* controlBone = nullptr;
    float initialWorldX = 0.0f;
    float initialWorldY = 0.0f;
    float initialWorldScale = 1.0f;
    float screenX = 0.0f;
    float screenY = 0.0f;
};

struct SpineParityStats {
    size_t layerCount = 0;
    bool softMaskActive = false;
    size_t slotOverrideMatchCount = 0;
    size_t introCutCount = 0;
    size_t repeatingOverlayCount = 0;
    size_t idleRPoolCount = 0;
    bool idleRConfigured = false;
    int idleRTriggerCount = 0;
    int introCutTransitions = 0;
    int finalCutPostTriggers = 0;
    float maxFadeAlpha = 0.0f;
    float minZoomScale = 1.0f;
    float maxZoomScale = 1.0f;
    float minMaskLagX = 0.0f;
    float maxMaskLagX = 0.0f;
    float minMaskLagY = 0.0f;
    float maxMaskLagY = 0.0f;
    float minMaskLagScale = 1.0f;
    float maxMaskLagScale = 1.0f;
};

class SpineCharacter {
public:
    SpineCharacter();
    ~SpineCharacter();

    SpineCharacter(const SpineCharacter&) = delete;
    SpineCharacter& operator=(const SpineCharacter&) = delete;

    bool load(std::unique_ptr<spine::TextureLoader> textureLoader,
              const CharacterConfig& config,
              bool playIntro = true);
    void unload();

    void setEventCallback(std::function<void(const std::string& stringValue, const std::string& eventName)> cb);
    void setTalkCompleteCallback(std::function<void()> cb);
    void setBgmCallback(std::function<void()> cb);
    void setIntroCutCallback(std::function<void(int cutIndex, bool hasSeed, int seed)> cb);
    void setFinalCutPostCallback(std::function<void(float durationMs)> cb);
    void setInteractionBusy(bool busy) { m_interactionBusy = busy; }

    void resizeViewport(float width, float height);
    void setCameraConfig(const ViewportCameraConfig& cam);
    const ViewportCameraConfig& cameraConfig() const { return m_cameraCfg; }
    void setDevCanvasZoom(float zoom);
    float devCanvasZoom() const { return m_devCanvasZoom; }
    void setParallaxPointer(float normX, float normY);

    void begin(bool skipIntro = false);
    void skipActiveIntro();
    void update(float dtSeconds,
                const std::function<void()>& preApplyHook = nullptr,
                const std::function<void()>& preTransformHook = nullptr);

    struct TrackInfo {
        std::string name;
        float time = 0.0f;
        float duration = 0.0f;
        bool paused = false;
        bool loop = false;
    };

    void spineAnimationControl(const std::string& actionKey, const std::string& status);
    void playAnimation(const std::string& animName, int trackIndex = 0, bool loop = true);
    void clearTrack(int trackIndex);
    void setTrackPaused(int trackIndex, bool paused);
    void seekTrack(int trackIndex, float timeSec);
    TrackInfo getTrackInfo(int trackIndex) const;
    void resetToIdlePose();
    void applyPoseNow();
    void rebuildBoneAnchors();
    void setPureMode(bool enabled);
    bool isPureMode() const { return m_pureMode; }
    void playInteractionRule(const std::vector<PlayEntry>& entries);
    void endPatInteraction();
    void clearPendingPatAfter();
    std::string spineTalkAnimationControl();
    bool playTalkAnimation(const std::string& talkPrefix);
    void clearTalkTracks();
    void replayIntro();
    void playIdle();
    void applySlotOverrides(const std::vector<SlotOverrideRule>& rules);
    void startIdleRTimer();
    void interruptIdleR(float mixDuration = 0.2f);
    void stopIdleR() { interruptIdleR(0.2f); }

    bool isLoaded() const { return m_student != nullptr && m_student->skeleton != nullptr; }
    bool isIdleReady() const { return m_hasStartedIdle; }
    bool isTrack0Idle() const;
    bool isStartAnimPlaying() const { return m_isStartAnimPlaying; }
    bool isIdleRPlaying() const { return m_isIdleRPlaying; }
    float viewportWidth() const { return m_viewportW; }
    float viewportHeight() const { return m_viewportH; }
    float elapsedTime() const { return m_elapsedTime; }
    float track0Time() const;

    spine::Skeleton* skeleton() const { return m_student ? m_student->skeleton.get() : nullptr; }
    spine::AnimationState* animationState() const { return m_student ? m_student->state.get() : nullptr; }
    const std::vector<SpineLayer*>& sortedLayers() const { return m_sortedLayers; }
    const SpineLayer* studentLayer() const { return m_student; }

    const CharacterConfig& config() const { return m_config; }
    CharacterConfig& mutableConfig() { return m_config; }
    const std::vector<std::string>& animationNames() const { return m_animationNames; }
    const std::vector<std::string>& talkSentences() const { return m_talkSentences; }
    const std::string& currentTrack0Anim() const { return m_currentTrack0Anim; }
    const SkeletonBoundsRect& initialBounds() const { return m_initialBounds; }
    const std::string& lastError() const { return m_lastError; }
    const MaskLagOffset& maskLagOffset() const { return m_cameraMaskLag.offset(); }
    const std::unordered_map<std::string, TouchBoneAnchor>& touchBoneMap() const { return m_touchBoneMap; }
    const SpineParityStats& parityStats() const { return m_parityStats; }

    struct MemorialBubbleAnchor {
        bool valid = false;
        float x = 0.0f;
        float y = 0.0f;
        int tailSide = 0; // -1=None (centered pill), 0=Left, 1=Right
    };

    bool getFadeOverlay(float outRgba[4]) const;
    void worldToScreen(float wx, float wy, float& outSX, float& outSY) const;
    void screenToWorld(float sx, float sy, float& outWX, float& outWY) const;
    MemorialBubbleAnchor computeSpeechBubbleAnchor(float dpiScale,
                                                   const std::string& tailOverride = "auto",
                                                   float offsetX1080 = 0.0f,
                                                   float offsetY1080 = 0.0f) const;
    float effectiveCamX() const;
    float effectiveCamY() const;
    float effectiveCamZoom() const;

private:
    struct ScheduledTask {
        float remainingSec = 0.0f;
        std::function<void()> run;
    };

    struct FadeTransition {
        bool active = false;
        float startOpacity = 0.0f;
        float targetOpacity = 0.0f;
        float elapsedSec = 0.0f;
        float durationSec = 0.2f;
    };

    struct ZoomTransition {
        bool active = false;
        float startScale = 1.0f;
        float targetScale = 1.0f;
        float startOffsetX = 0.0f;
        float startOffsetY = 0.0f;
        float targetOffsetX = 0.0f;
        float targetOffsetY = 0.0f;
        float elapsedSec = 0.0f;
        float durationSec = 0.6f;
    };

    struct SlotFxEntry {
        spine::Slot* slot = nullptr;
        float baseR = 1.0f, baseG = 1.0f, baseB = 1.0f, baseA = 1.0f;
        float lastAppliedA = 1.0f;
        bool hasVisible = false;
        bool visible = true;
        bool hasAlphaMult = false;
        float alphaMult = 1.0f;
        bool hasForceAlpha = false;
        float forceAlpha = 1.0f;
        bool hasTint = false;
        std::array<float, 3> tint = {1.0f, 1.0f, 1.0f};
    };

    struct RepeatingIdleAnim {
        SpineLayer* target = nullptr;
        PlayEntry item;
        float waitSec = 0.0f;
        bool waitingTimer = true;
        bool completedOnce = false;
    };

    struct EntryNextStatus {
        std::string actionKey;
        std::string nextStatus;
    };

    struct DeferredListenerAction {
        enum class Kind {
            SpineEvent,
            StartComplete,
            IdleRComplete,
            TalkSlotComplete,
            PatWaitAnimComplete,
            RepeatingOverlayDone,
            NextStatus
        };
        Kind kind = Kind::SpineEvent;
        std::string str1;
        std::string str2;
        int trackIndex = 0;
        size_t overlayIdx = 0;
    };

    void flushDeferredListenerActions();

    std::unique_ptr<SpineLayer> createLayer(const std::string& name,
                                            const std::filesystem::path& skelPath,
                                            const std::filesystem::path& atlasPath,
                                            int zIndex,
                                            bool isStudent);
    void rebuildSortedLayers();
    void updateLayerTransform(SpineLayer& layer);
    void resizeAllLayers();
    void captureInitialBoneAnchors();
    void updateTouchBoneScreenPoints();
    void discoverTalkSentences();
    void detectSoftMask(SpineLayer& layer) const;
    void computeLayerBounds(SpineLayer& layer) const;
    void applySlotOverridesStep();

    void playHomeSequence(bool forceSkipIntro);
    void onStartComplete();
    void interruptDeferrableIdleOverlays();
    bool canRunDeferrableOverlay(const RepeatingIdleAnim& ov) const;
    void startRepeatingIdleAnim(SpineLayer* target, const PlayEntry& item);
    void triggerRepeatingIdleAnim(size_t idx);
    void rescheduleRepeatingIdleAnim(size_t idx);
    int playEntries(const std::vector<PlayEntry>& entries, const std::string& actionKey, const std::string& status);
    void scheduleEffects(const std::vector<PlayEffectTrigger>& effects, float trackTime);
    void applyEffectNow(const PlayEffectTrigger& eff);
    void updateScheduledEffects(float dt);
    void updateIntroCuts();
    void updateParallax(float dt);
    bool isStartTrack0Entry(spine::TrackEntry* entry) const;
    SpineLayer* findSceneLayer(const std::string& sceneName) const;
    std::vector<int> getInteractionSlots() const;
    float rand01();

    CharacterConfig m_config;
    std::unique_ptr<spine::TextureLoader> m_textureLoader;
    std::vector<std::unique_ptr<SpineLayer>> m_ownedLayers;
    std::vector<SpineLayer*> m_sortedLayers;
    SpineLayer* m_student = nullptr;
    std::unordered_map<std::string, SpineLayer*> m_extraScenes;

    std::vector<std::string> m_animationNames;
    std::vector<std::string> m_talkSentences;
    size_t m_currentSentenceIndex = 0;
    std::string m_currentTrack0Anim;
    SkeletonBoundsRect m_initialBounds;
    std::string m_lastError;

    std::unordered_map<std::string, TouchBoneAnchor> m_touchBoneMap;
    std::vector<SlotFxEntry> m_slotFxEntries;
    std::unordered_set<std::string> m_idleAnimNames;
    std::unordered_set<std::string> m_startTrack0Names;
    std::unordered_set<int> m_deferrableIdleSlots;

    ViewportCameraConfig m_cameraCfg;
    float m_viewportW = 1280.0f;
    float m_viewportH = 720.0f;
    float m_parallaxTargetX = 0.0f;
    float m_parallaxTargetY = 0.0f;
    float m_parallaxCurX = 0.0f;
    float m_parallaxCurY = 0.0f;

    float m_effectZoomScale = 1.0f;
    float m_effectZoomOffsetX = 0.0f;
    float m_effectZoomOffsetY = 0.0f;
    float m_devCanvasZoom = 1.0f;
    bool m_pureMode = false;
    ZoomTransition m_zoomTransition;

    float m_fadeOpacity = 0.0f;
    std::array<float, 3> m_fadeColor = {1.0f, 1.0f, 1.0f};
    FadeTransition m_fadeTransition;

    std::vector<ScheduledTask> m_scheduledTasks;
    std::vector<RepeatingIdleAnim> m_repeatingOverlays;
    std::vector<DeferredListenerAction> m_deferredActions;
    std::unordered_map<spine::TrackEntry*, size_t> m_entryRepeatMap;
    std::unordered_map<spine::TrackEntry*, EntryNextStatus> m_entryNextStatusMap;

    bool m_suppressListenerEvents = false;
    bool m_talkActive = false;
    bool m_hasStartedIdle = false;
    bool m_isStartAnimPlaying = false;
    bool m_isIdleRPlaying = false;
    bool m_playedAdditionalOverlays = false;
    bool m_interactionBusy = false;
    int m_idleRTrackIndex = 3;
    int m_lastIdleRPoolIndex = -1;
    bool m_idleRTimerActive = false;
    float m_idleRTimerRemaining = 0.0f;
    std::string m_currentPatType = "pat2";

    std::vector<PlayEntry> m_pendingPatAfter;
    std::vector<std::pair<int, std::string>> m_pendingPatWaitAnims;
    std::string m_pendingPatActionKey = "pat";
    std::vector<int> m_activeTalkSlots;

    float m_elapsedTime = 0.0f;
    int m_lastIntroCutIdx = -1;
    bool m_firedFinalCutPost = false;

    CameraMaskLag m_cameraMaskLag;
    uint32_t m_rngState = 0xBA5E1234u;
    SpineParityStats m_parityStats;

    std::function<void(const std::string&, const std::string&)> m_eventCallback;
    std::function<void()> m_talkCompleteCallback;
    std::function<void()> m_bgmCallback;
    std::function<void(int, bool, int)> m_introCutCallback;
    std::function<void(float)> m_finalCutPostCallback;
};

} // namespace ba
