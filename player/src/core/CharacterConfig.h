#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace ba {

struct BoneBinding {
    std::string hitbox;
    std::string control;
};

struct SoftMaskConfig {
    bool disabled = false;
    std::string bgMaskSlot = "BG_Clipping_area";
    std::string chaMaskSlot = "Cha_Clipping_area";
    std::string bgLightPrefix = "BG_Tank_Light_01_";
    std::string chaLightPrefix = "light_";
    float softness = 0.35f;
};

struct ExtraSceneConfig {
    std::string resourceName;
    int zIndex = 0;
};

struct SlotOverrideRule {
    std::string pattern;
    bool hasVisible = false;
    bool visible = true;
    bool hasAlphaMult = false;
    float alphaMult = 1.0f;
    bool hasForceAlpha = false;
    float forceAlpha = 1.0f;
    bool hasTint = false;
    std::array<float, 3> tint = {1.0f, 1.0f, 1.0f};
};

struct IntroCut {
    std::string name;
    float start = 0.0f;
    float end = 0.0f;
    bool hasSeed = false;
    int seed = 0;
};

struct MaskPhaseRule {
    bool pan = true;
    bool zoom = true;
    bool absoluteZoom = false;
    float zoomMultiplier = 1.0f;
};

struct MaskCameraTrackConfig {
    MaskPhaseRule beforeZoom{true, true, false, 1.0f};
    MaskPhaseRule duringZoom{true, true, false, 1.0f};
    MaskPhaseRule afterZoom{true, false, false, 1.0f};
    bool resetOnIdle = false;
};

struct FadeEffect {
    bool valid = false;
    float delay = 0.0f;
    float duration = 0.2f;
    std::array<float, 3> color = {1.0f, 1.0f, 1.0f};
};

enum class PlayEffectType {
    FadeIn,
    FadeOut,
    ZoomIn,
    ZoomOut,
    ObjectShow,
    ObjectHide,
};

struct PlayEffectTrigger {
    PlayEffectType type = PlayEffectType::FadeIn;
    float delay = 0.0f;
    bool hasDuration = false;
    float duration = 0.2f;
    std::array<float, 3> color = {1.0f, 1.0f, 1.0f};
    bool hasScale = false;
    float scale = 1.0f;
    bool hasX = false;
    float x = 0.0f;
    bool hasY = false;
    float y = 0.0f;
    std::vector<std::string> targets;
};

struct PlayAudioTrigger {
    bool valid = false;
    std::string name;
    bool hasDelay = false;
    float delay = 0.0f;
};

struct PlayEntry {
    std::string name;
    std::string scene;
    int slot = 0;
    bool loop = false;
    bool hasMix = false;
    float mix = 0.2f;
    bool hasDelay = false;
    float delay = 0.0f;
    bool hasSpeed = false;
    float speed = 1.0f;
    bool hasStart = false;
    float start = 0.0f;
    bool hasEnd = false;
    float end = 0.0f;
    bool hasDuration = false;
    float duration = 0.0f;
    bool hasOutroMix = false;
    float outroMix = 0.0f;
    bool hasRepeatDelay = false;
    float repeatDelayMin = 0.0f;
    float repeatDelayMax = 0.0f;
    bool hasExtraLoop = false;
    int extraLoopMin = 0;
    int extraLoopMax = 0;
    bool deferOnInteraction = false;
    std::string nextStatus;
    PlayAudioTrigger audio;
    std::vector<PlayEffectTrigger> effects;
    FadeEffect fadeOut;
};

struct InteractionPlayRule {
    std::vector<PlayEntry> main;
    std::vector<PlayEntry> after;
};

struct IdleRPoolEntry {
    float weight = 1.0f;
    std::vector<PlayEntry> main;
};

struct IdleRRule {
    bool valid = false;
    bool hasDelayMs = false;
    float delayMinMs = 15000.0f;
    float delayMaxMs = 15000.0f;
    bool hasOutroMix = false;
    float outroMix = 0.2f;
    std::vector<PlayEntry> main;
    std::vector<IdleRPoolEntry> pool;
};

struct TalkMixEntry {
    int slot = 0;
    bool hasIn = false;
    float inMix = 0.2f;
    bool hasOut = false;
    float outMix = 0.2f;
};

struct PlayRuleConfig {
    bool hasStart = false;
    std::vector<PlayEntry> start;
    std::vector<PlayEntry> additionalanim;
    bool hasIdle = false;
    std::vector<PlayEntry> idle;
    bool hasHome = false;
    std::vector<PlayEntry> homeMain;
    IdleRRule idle_r;
    InteractionPlayRule pat1;
    bool hasPat2 = false;
    InteractionPlayRule pat2;
    InteractionPlayRule look;
    InteractionPlayRule cheek;
    std::unordered_map<std::string, TalkMixEntry> talkMix;
};

struct PhysicsConfig {
    float maxX = 160.0f;
    float maxY = 120.0f;
    float minX = -160.0f;
    float minY = -120.0f;
    float scaleX = 320.0f;
    float scaleY = 200.0f;
    std::string mode;
    std::vector<std::string> followBones;
};

struct HitboxBounds {
    bool valid = false;
    float halfW = 0.08f;
    float halfH = 0.10f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float angle = 0.0f;
};

struct SubtitleLine {
    std::string anim;
    std::string file;
    std::string subtitle;
    bool append = false;
    bool reset = false;
    float charSpeedMs = 0.0f;
    std::filesystem::path audioPath;
};

struct SubtitleStyleConfig {
    bool show = true;
    float size = 30.0f;
    float posX = 4.5f;
    float posY = 11.0f;
    std::array<float, 3> color = {245.0f / 255.0f, 245.0f / 255.0f, 247.0f / 255.0f};
};

struct PostProcessParams {
    bool hasAnyEffect = false;
    bool useLinear = true;

    bool useColorAdj = false;
    float initialExposure = 0.0f;
    float postExposure = 0.0f;
    float contrast = 0.0f;
    float saturation = 0.0f;
    std::array<float, 3> colorFilter = {1.0f, 1.0f, 1.0f};
    bool isIntroFlashVolume = false;

    bool useLGG = false;
    std::array<float, 4> lift = {1.0f, 1.0f, 1.0f, 0.0f};
    std::array<float, 4> gamma = {1.0f, 1.0f, 1.0f, 0.0f};
    std::array<float, 4> gain = {1.0f, 1.0f, 1.0f, 0.0f};

    bool useCA = false;
    float caIntensity = 0.0f;

    bool useDOF = false;
    float baseDofRadius = 0.0f;
    float dofRadius = 0.0f;

    bool usePanini = false;
    float paniniDistance = 0.0f;
    float paniniCrop = 0.0f;

    bool colorFilterEdited = false;
    bool ecoMode = false;

    bool toggleCA = true;
    bool toggleColorAdj = true;
    bool toggleDOF = true;
    bool toggleLGG = true;
    bool togglePanini = true;
    bool toggleLinear = true;
    bool toggleHdr = true;
    bool toggleMsaa = true;
};

struct CharacterConfig {
    std::filesystem::path rootDir;
    std::string sid;
    std::string displayName;
    std::string resourceId;
    std::string bgmFile;
    std::string voiceRedirect;
    std::unordered_map<std::string, std::string> audioPathRedirect;
    std::unordered_map<std::string, std::string> audioNameRedirect;
    std::filesystem::path skelPath;
    std::filesystem::path atlasPath;
    std::filesystem::path bgmPath;

    float scale = 1.0f;
    int zIndex = 0;
    std::string cameraBone;
    std::string panBone;

    std::unordered_map<std::string, BoneBinding> boneBindings;
    std::vector<std::string> boneOrder;
    SoftMaskConfig softMask;
    std::vector<ExtraSceneConfig> extraScenes;
    std::vector<SlotOverrideRule> slotOverrides;
    std::vector<IntroCut> introCuts;
    MaskCameraTrackConfig maskCameraTrack;
    float cameraCutPosThreshold = 90.0f;
    float cameraCutScaleThreshold = 0.12f;
    float bokehZoomStart = 4.5f;
    float bokehZoomEnd = 15.5f;
    float glitterZoomEnd = 15.5f;
    float postProcessIntroMs = 1400.0f;
    bool postProcessCutTransition = true;
    float postProcessCutTransitionMs = 800.0f;
    bool patWaitStartPat1 = true;
    bool patWaitStartPat2 = true;

    // Default camera properties from project.json
    float defaultL2dScale = 0.8f;
    float defaultL2dOffsetX = 0.0f;
    float defaultL2dOffsetY = 50.0f;
    bool defaultEnableParallax = false;
    float defaultParallaxStrength = 0.0f;
    float defaultBgmVolume = 0.10f;
    float defaultVoiceVolume = 0.30f;
    bool defaultEcoMode = false;
    bool defaultClickFx = true;
    bool defaultClickFxClick = true;
    bool defaultClickFxTrail = true;
    bool defaultBokehShow = true;
    float defaultBokehOpacity = 1.0f;
    bool defaultGlitterShow = true;
    float defaultGlitterOpacity = 1.0f;
    SubtitleStyleConfig defaultSubtitleStyle;

    // Complete playRule.json state
    PlayRuleConfig playRule;

    // Mirrored compatibility fields (used by TouchPhysics / DevToolsPanel)
    std::string talkBone;
    std::string talk2Bone;
    std::string lookBone;
    std::string pat1Bone;
    std::string pat2Bone;
    std::string cheekBone;

    PhysicsConfig lookClamp{160.0f, 95.0f, -160.0f, -95.0f, 320.0f, 200.0f, "", {}};
    PhysicsConfig pat1Physics{160.0f, 120.0f, -160.0f, -120.0f, 320.0f, 200.0f, "", {}};
    bool hasPat1Physics = false;
    PhysicsConfig pat2Physics{120.0f, 120.0f, -120.0f, -120.0f, 200.0f, 200.0f, "", {}};
    bool hasPat2Physics = false;

    HitboxBounds pat1Bounds;
    HitboxBounds pat2Bounds;
    HitboxBounds talkBounds;
    HitboxBounds talk2Bounds;
    HitboxBounds lookBounds;
    HitboxBounds cheekBounds;

    std::vector<PlayEntry> startAnims;
    std::vector<PlayEntry> idleAnims;
    std::vector<PlayEntry> additionalAnims;
    InteractionPlayRule patRule;
    InteractionPlayRule lookRule;
    InteractionPlayRule cheekRule;

    std::vector<SubtitleLine> subtitles;
    PostProcessParams postProcess;

    bool valid = false;
    std::string errorMessage;
};

CharacterConfig loadCharacterConfig(const std::filesystem::path& folderPath);
bool applyPlayRuleJson(const std::string& resolvedRuleJson, CharacterConfig& cfg);
bool saveHitboxAndSubtitleToInfoJson(const CharacterConfig& cfg, std::string* outErr = nullptr);

} // namespace ba
