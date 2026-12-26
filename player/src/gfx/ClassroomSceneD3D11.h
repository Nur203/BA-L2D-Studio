#pragma once

// Reusable native D3D11 + Spine 4.2 Shittim Chest classroom & close-up module.
// Zero RmlUi/WebView dependencies so it can be shared with ba_l2d_windows.exe.

#include "gfx/D3D11TextureLoader.h"
#include "gfx/SpineRendererD3D11.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace spine {
class AnimationState;
class AnimationStateData;
class Atlas;
class Attachment;
class Bone;
class Skeleton;
class SkeletonData;
}  // namespace spine

namespace ba {

struct ClassroomTalkReaction {
  std::filesystem::path voiceFile;
  std::string voiceFilename;
  std::string speaker;
  std::string subtitle;
  std::string expression;
  float durationSec = 3.2f;
  bool isCloseUpTalk = false;
  bool clearExprAfter = false;
  bool isIdleChatter = false;
};

enum class BubbleTailSide : uint8_t { Left = 0, Right, Top };

struct ClassroomBubbleAnchor {
  bool valid = false;
  bool isCloseUp = false;
  BubbleTailSide tailSide = BubbleTailSide::Left;
  float x = 0.0f;  // screen px
  float y = 0.0f;  // screen px
};

struct ClassroomHitboxRects {
  bool valid = false;
  float patX = 0.0f, patY = 0.0f, patW = 0.0f, patH = 0.0f;
  float talkX = 0.0f, talkY = 0.0f, talkW = 0.0f, talkH = 0.0f;
};

struct ClassroomBubbleOffset {
  std::string side = "auto";  // "auto", "left", "right"
  float x = 0.0f;
  float y = 0.0f;
};

struct ClassroomVoiceEntry {
  std::string voice;
  std::string voiceNext;
  std::string expression;
  std::string text;
  std::string group;
};

struct ClassroomVoiceCatalogItem {
  std::string pose;
  std::string voice;
  std::string text;
};

struct ClassroomFramingConfig {
  std::string stageIdle = "random";
  float stageZoom = 1.0f;
  float stageOffsetX = 0.0f;
  float stageOffsetY = 0.0f;
  float stageTimeScale = 1.0f;
  int stageTargetFps = 30;
  std::string stageBubbleSide = "auto";
  float stageBubbleX = 0.0f;
  float stageBubbleY = 0.0f;
  float closeupScale = 1.0f;
  float closeupOffsetX = 0.0f;
  float closeupOffsetY = 0.0f;
  float closeupEyeStrength = 0.85f;
  float closeupPatStrength = 0.85f;
  float closeupBubbleX = 0.0f;  // 0 Arona, 40 Plana in MakeDefaultFramingConfig
  float closeupBubbleY = 0.0f;
  bool closeupShowBubble = true;
  bool hitboxesShow = false;
  float patX = 0.24f;
  float patY = 0.08f;
  float patW = 0.52f;
  float patH = 0.30f;
  float talkX = 0.18f;
  float talkY = 0.39f;
  float talkW = 0.64f;
  float talkH = 0.44f;
  float voiceVolume = 0.85f;
  bool voiceMuted = false;
  float holoDurationMs = 1000.0f;
  float holoGlow = 1.0f;
  std::vector<ClassroomVoiceEntry> workIns;
  std::vector<ClassroomVoiceEntry> talks;
  std::unordered_map<std::string, ClassroomBubbleOffset> classroomBubbles;
};

class ClassroomSceneD3D11 {
 public:
  ClassroomSceneD3D11();
  ~ClassroomSceneD3D11();

  ClassroomSceneD3D11(const ClassroomSceneD3D11&) = delete;
  ClassroomSceneD3D11& operator=(const ClassroomSceneD3D11&) = delete;

  bool Init(ID3D11Device* device,
            const std::filesystem::path& shittimAssetsDir,
            const std::filesystem::path& spineShaderPath);
  void Shutdown();
  void UnloadTheme();

  // ALWAYS disposes Close-Up and stays in Classroom (CloseUpMode::Idle). Never forces Close-Up.
  bool LoadTheme(bool isPlana);
  bool SetTheme(bool isPlana) { return LoadTheme(isPlana); }
  bool IsPlana() const { return m_isPlana; }
  bool IsLoaded() const { return m_room.skeleton != nullptr; }

  static std::unordered_map<std::string, ClassroomBubbleOffset> MakeDefaultClassroomBubbles(
      bool isPlana);
  static ClassroomFramingConfig MakeDefaultFramingConfig(bool isPlana);
  static std::vector<std::string> GetThemeIdles(bool isPlana);
  static std::vector<std::string> GetThemeExpressions(bool isPlana);
  static std::vector<std::string> GetThemeVoices(bool isPlana);
  static std::vector<ClassroomVoiceCatalogItem> GetThemeClassroomVoices(bool isPlana);

  bool LoadDevToolsConfig(const std::filesystem::path& devtoolsJsonPath);
  bool SaveDevToolsConfig(const std::filesystem::path& devtoolsJsonPath) const;
  size_t GetClassroomBubbleCount(bool isPlana) const;
  bool HasDevToolsOverrides() const { return m_hasDevToolsOverrides; }

  void Resize(uint32_t width, uint32_t height);
  void SetStageCenterNorm(float normX);
  void SetFramingConfig(const ClassroomFramingConfig& cfg);
  const ClassroomFramingConfig& GetFramingConfig() const { return m_framing; }
  ClassroomFramingConfig& GetThemeFramingConfig(bool isPlana) {
    return isPlana ? m_planaFraming : m_aronaFraming;
  }
  const ClassroomFramingConfig& GetThemeFramingConfig(bool isPlana) const {
    return isPlana ? m_planaFraming : m_aronaFraming;
  }
  void ResetThemeFramingToDefault(bool isPlana);
  void ApplyClassroomIdle(const std::string& idleName);
  ClassroomTalkReaction ReplayTransition();
  bool HasCloseAnim(const std::string& baseName) const;
  void TriggerCloseTestAnim(const std::string& baseName);
  ClassroomTalkReaction PreviewCustomTalk(const ClassroomVoiceEntry& entry);
  ClassroomTalkReaction PreviewClassroomVoice(const std::string& voiceFilename) const;

  // Pointer & Hitbox state machine (Pat / Look / Talk in Close-Up, character click in Classroom).
  void SetPointer(float clientX, float clientY, bool active);
  std::optional<ClassroomTalkReaction> OnPointerDown(float clientX, float clientY);
  void OnPointerMove(float clientX, float clientY);
  std::optional<ClassroomTalkReaction> OnPointerUp(float clientX, float clientY);
  void CancelPointerInteraction();

  // Voice & 30 Hz RMS lip-sync + Track 3 expressions
  size_t StartVoiceLipSync(const std::filesystem::path& voiceFile);
  void SetVoicePlaybackTime(float posSec);
  void SetVoiceSpeaking(bool speaking);
  void SetExpression(const std::string& exprId);
  void ClearExpression(bool blinkMasked = true);
  const std::string& GetActiveExpression() const { return m_activeExpr; }

  void Update(float dtSec);
  void Draw(ID3D11DeviceContext* ctx, ID3D11RenderTargetView* rtv);

  // Polls queued reactions (classroom idle inPool/talkPool/sequences, or workIn greeting).
  std::optional<ClassroomTalkReaction> ConsumePendingReaction();
  // Signals host to immediately clear classroom exit subtitle on Demat -> Mat boundary.
  bool ConsumeHideBubbleSignal();
  void CancelIdleVoiceScheduler();
  void ScheduleClassroomIdleVoices();

  bool HitTestClassroomCharacter(float clientX, float clientY) const;
  bool HitTestCharacter(float clientX, float clientY) const {
    return HitTestClassroomCharacter(clientX, clientY);
  }
  ClassroomTalkReaction TriggerTalk();
  ClassroomTalkReaction TriggerCloseUpTalk();
  ClassroomTalkReaction TriggerCloseUp();
  void DismissCloseUp();
  void ResetCloseUp();

  bool IsCloseUpActive() const { return m_closeMode != CloseUpMode::Idle; }
  bool IsCloseUpInteractive() const { return m_closeMode == CloseUpMode::Active; }
  bool IsCloseUpTransitioning() const {
    return m_closeMode == CloseUpMode::React || m_closeMode == CloseUpMode::Demat ||
           m_closeMode == CloseUpMode::Mat || m_closeMode == CloseUpMode::ExitPre ||
           m_closeMode == CloseUpMode::Exiting || m_closeMode == CloseUpMode::ReturnMat;
  }
  bool GetCloseUpScreenRect(float& x0, float& y0, float& x1, float& y1) const;
  ClassroomHitboxRects GetCloseUpHitboxes() const;
  ClassroomBubbleAnchor GetBubbleAnchor(float stageLeftPx,
                                        float stageRightPx,
                                        const std::string& activeSpeaker = {},
                                        const std::string& activeVoiceFile = {},
                                        float dpiScale = 1.0f) const;
  float GetSpeechBubbleOpacity() const { return m_bubbleOpacity; }
  float GetBubbleOpacity() const { return m_bubbleOpacity; }
  std::filesystem::path PickDefaultBgm() const;
  std::filesystem::path ResolveBgmTrack(const std::string& trackId) const;
  std::string StatusSummary() const;

 private:
  enum class CloseUpMode : uint8_t { Idle = 0, React, Demat, Mat, Active, ExitPre, Exiting, ReturnMat };
  enum class ClosePointerMode : uint8_t { None = 0, PendingHold, Pat, Look };
  enum class SlotFilter : uint8_t { All = 0, BgOnly, NonBgOnly };
  enum class IdleSchedState : uint8_t {
    Off = 0,
    WaitingInDelay,
    PlayingSequence,
    WaitingSeqGap,
    WaitingLoops,
    WaitingTalkDelay
  };

  struct CharAnchor {
    float x = -580.0f;
    float y = 420.0f;
    float leftX = -648.0f;
    float rightX = -512.0f;
    float torsoY = 460.0f;
  };

  struct SpineInstance {
    std::unique_ptr<spine::Atlas> atlas;
    std::unique_ptr<spine::SkeletonData> skeletonData;
    std::unique_ptr<spine::Skeleton> skeleton;
    std::unique_ptr<spine::AnimationStateData> stateData;
    std::unique_ptr<spine::AnimationState> state;
    bool isPma = false;
  };

  struct CameraRect {
    float x = -1440.0f;
    float y = -60.0f;
    float w = 2880.0f;
    float h = 1980.0f;
  };

  struct MouthShapeRef {
    size_t slotIndex = 0;
    spine::Attachment* attachment = nullptr;
  };

  struct CharBox {
    float cx = 0.0f;
    float cy = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    bool valid = false;
  };

  struct SavedMouthSlot {
    size_t slotIndex = 0;
    spine::Attachment* attachment = nullptr;
    float alpha = 1.0f;
  };

  bool InitHoloPipeline();
  void ShutdownHoloPipeline();
  bool EnsureHoloTarget();
  void ReleaseHoloTarget();

  int ClassifyRoomSlotGroup(const std::string& slotName) const;
  CharBox ExtractGroupBounds(spine::Skeleton& skeleton, int targetGroup) const;
  CharBox ExtractCharBounds(spine::Skeleton& skeleton, SlotFilter filter) const;
  void DrawHoloTriangles(ID3D11DeviceContext* ctx,
                         const CharBox& charBox,
                         const CameraRect& cam,
                         const float col[3],
                         float effGlow,
                         float alphaAmt,
                         int layer);
  void DrawSkeletonRun(ID3D11DeviceContext* ctx,
                       spine::Skeleton& skeleton,
                       const float mvp[16],
                       bool pma,
                       size_t drawOrderStart,
                       size_t drawOrderEnd);
  void DrawSkeletonRunWithHolo(ID3D11DeviceContext* ctx,
                               ID3D11RenderTargetView* targetRtv,
                               spine::Skeleton& skeleton,
                               const float mvp[16],
                               const CameraRect& cam,
                               bool pma,
                               size_t drawOrderStart,
                               size_t drawOrderEnd,
                               const CharBox& groupBox,
                               const float col[3],
                               float mixAmt,
                               float glowAmt,
                               float alphaAmt,
                               bool drawBackTris,
                               bool drawFrontTris);
  void DrawRoomDematSplit(ID3D11DeviceContext* ctx, ID3D11RenderTargetView* targetRtv);
  void DrawSkeletonWithHolo(ID3D11DeviceContext* ctx,
                            ID3D11RenderTargetView* targetRtv,
                            spine::Skeleton& skeleton,
                            const float mvp[16],
                            const CameraRect& cam,
                            bool pma,
                            SlotFilter filter,
                            const float col[3],
                            float mixAmt,
                            float glowAmt,
                            float alphaAmt);
  void DrawSkeletonFiltered(ID3D11DeviceContext* ctx,
                            spine::Skeleton& skeleton,
                            const float mvp[16],
                            bool pma,
                            SlotFilter filter);

  bool LoadSkeleton(const std::filesystem::path& skelPath,
                    const std::filesystem::path& atlasPath,
                    SpineInstance& out,
                    float defaultMix);
  bool EnsureCloseUpLoaded();
  void ReleaseCloseUpResources();
  void UnloadCloseUp();
  void InitCloseUpLipSync();
  void UpdateCloseUpLipSync(float dtSec);
  void ApplyCloseUpLipSyncOverride(std::vector<SavedMouthSlot>& saved, float& savedBoneScaleX);
  void RestoreCloseUpLipSyncOverride(const std::vector<SavedMouthSlot>& saved, float savedBoneScaleX);
  void UpdateCloseUpBoneTracking(float dtSec);
  void UpdateCloseUpExprReset(float dtSec);
  void UpdateHologramState(float dtSec);
  void ComputeCloseUpCamera();
  void ComputeCamera(float dtSec);

  std::string PickIdleForTheme(bool isPlana, spine::SkeletonData& skelData);
  void RollCompanionIdle(bool isPlana, spine::SkeletonData& skelData, const std::string& baseIdle);
  void ApplyRoomIdlePose();
  void ResolveTouchAnims(spine::SkeletonData& skelData, const std::string& idleAnim);
  void ComputeCharFocus(spine::SkeletonData& skelData, const std::string& chosenIdle);
  void StartLookInteraction();
  void EndPatOrLookInteraction();
  void StartIdleVoiceDelay(bool isFirst);
  void UpdateIdleVoiceScheduler(float dtSec);
  ClassroomTalkReaction BuildClassroomVoiceReaction(const std::string& voiceFilename,
                                                    bool isIdleChatter) const;
  ClassroomTalkReaction BuildWorkInReaction();
  ClassroomTalkReaction BuildExitReaction();
  ClassroomTalkReaction StartCloseUpSequence(std::vector<ClassroomTalkReaction> steps);

  ID3D11Device* m_device = nullptr;
  std::filesystem::path m_assetsDir;
  std::unique_ptr<D3D11TextureLoader> m_textureLoader;
  SpineRendererD3D11 m_renderer;

  SpineInstance m_room;
  SpineInstance m_closeup;
  bool m_closeLoadedForPlana = false;
  CloseUpMode m_closeMode = CloseUpMode::Idle;
  float m_closeAlpha = 0.0f;
  float m_seatedAlpha = 1.0f;
  float m_seatedHoloMix = 0.0f;
  float m_seatedHoloGlow = 0.0f;
  float m_holoMix = 0.0f;
  float m_holoGlow = 0.0f;
  float m_holoClock = 0.0f;
  float m_holoPhaseStart = 0.0f;
  float m_holoPhaseSeed = 1.0f;
  float m_bubbleOpacity = 1.0f;
  bool m_workInPending = false;
  bool m_pendingHideBubble = false;
  std::optional<ClassroomTalkReaction> m_pendingReaction;

  // Classroom idle inPool / talkPool / companion sequence scheduler
  IdleSchedState m_idleSched = IdleSchedState::Off;
  std::vector<std::string> m_activeSeq;
  size_t m_activeSeqIdx = 0;
  float m_idleTimerSec = 0.0f;
  float m_seqPlayElapsedSec = 0.0f;
  int m_lastTrack1LoopIdx = 0;
  int m_idleLoopCount = 0;
  int m_idleTargetLoops = 2;
  std::string m_lastIdleVoice;

  // Offscreen D3D11 hologram composite + 60-deg frosted glass triangle shaders
  Microsoft::WRL::ComPtr<ID3D11VertexShader> m_holoCompVs;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> m_holoCompPs;
  Microsoft::WRL::ComPtr<ID3D11Buffer> m_holoCompCb;
  Microsoft::WRL::ComPtr<ID3D11VertexShader> m_holoTriVs;
  Microsoft::WRL::ComPtr<ID3D11PixelShader> m_holoTriPs;
  Microsoft::WRL::ComPtr<ID3D11InputLayout> m_holoTriLayout;
  Microsoft::WRL::ComPtr<ID3D11Buffer> m_holoTriVb;
  Microsoft::WRL::ComPtr<ID3D11Buffer> m_holoTriCb;
  Microsoft::WRL::ComPtr<ID3D11SamplerState> m_holoSampler;
  Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_holoRaster;
  Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_holoDepth;
  Microsoft::WRL::ComPtr<ID3D11BlendState> m_holoBlendPma;
  Microsoft::WRL::ComPtr<ID3D11BlendState> m_holoBlendAdd;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> m_holoTex;
  Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_holoRtv;
  Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_holoSrv;
  uint32_t m_holoW = 0;
  uint32_t m_holoH = 0;

  CameraRect m_closeBounds{-560.0f, -820.0f, 1120.0f, 2170.0f};
  CameraRect m_closeCam{};
  float m_closeMvp[16]{};
  float m_closeScreenX0 = 0.0f;
  float m_closeScreenY0 = 0.0f;
  float m_closeScreenX1 = 0.0f;
  float m_closeScreenY1 = 0.0f;
  bool m_hasCloseScreenRect = false;

  // Close-up bones & Pat/Look/Talk pointer state machine
  spine::Bone* m_touchEyeBone = nullptr;
  spine::Bone* m_touchPointBone = nullptr;
  ClosePointerMode m_closePtrMode = ClosePointerMode::None;
  float m_ptrDownX = 0.0f;
  float m_ptrDownY = 0.0f;
  float m_ptrCurX = 0.0f;
  float m_ptrCurY = 0.0f;
  float m_pendingHoldSec = 0.0f;
  bool m_pendingStartedInTalk = false;
  float m_eyeLerpX = 0.0f;
  float m_eyeLerpY = 0.0f;
  float m_patLerpX = 0.0f;
  float m_patLerpY = 0.0f;

  // Multi-step close-up voice sequence (e.g. Plana work_in_1_1->1_2, Arona work_talk_7_1->7_2)
  std::vector<ClassroomTalkReaction> m_closeSeq;
  size_t m_closeSeqIdx = 0;
  float m_closeSeqElapsedSec = 0.0f;

  // Expression + blink-masked clear state (no invented random blink timer; Idle_01 blinks naturally)
  std::string m_activeExpr;
  bool m_exprBlinkResetActive = false;
  float m_exprBlinkResetTimer = 0.0f;
  bool m_exprTrack3Cleared = false;

  // 30 Hz RMS audio envelope lip-sync state
  std::vector<size_t> m_lipMouthSlots;
  MouthShapeRef m_lipClosed{};
  MouthShapeRef m_lipOpen{};
  spine::Bone* m_lipMouthBone = nullptr;
  bool m_lipSyncReady = false;
  bool m_voiceSpeaking = false;
  std::vector<float> m_lipEnvelope;
  float m_lipVoiceTime = 0.0f;
  float m_lipExternalTimeSec = -1.0f;
  float m_lipActiveBlend = 0.0f;
  float m_lipFast = 0.0f;
  float m_lipSlow = 0.0f;
  float m_lipOpenEma = 0.0f;
  float m_lipMorph = 0.0f;

  std::string m_idleAnim;
  std::string m_companionAnim;
  std::string m_touchMAnim;
  std::string m_touchAAnim;
  std::string m_compTouchMAnim;
  std::string m_compTouchAAnim;
  std::string m_lastIdleArona;
  std::string m_lastIdlePlana;
  std::unordered_set<std::string> m_bgSlotNames;
  std::unordered_set<std::string> m_companionSlotNames;
  CharAnchor m_charAnchorAll{};
  CharAnchor m_charAnchorArona{};
  CharAnchor m_charAnchorPlana{};
  bool m_hasDuoAnchors = false;

  bool m_isPlana = false;
  bool m_themeLoaded = false;
  uint32_t m_width = 1280;
  uint32_t m_height = 800;

  ClassroomFramingConfig m_aronaFraming{};
  ClassroomFramingConfig m_planaFraming{};
  ClassroomFramingConfig m_framing{};
  bool m_hasDevToolsOverrides = false;
  float m_targetAnchorX = 0.22f;
  float m_curAnchorX = 0.22f;
  float m_pointerNormX = 0.0f;
  float m_pointerNormY = 0.0f;
  bool m_pointerActive = false;

  std::mt19937 m_rng;
  size_t m_talkCursorArona = 0;
  size_t m_talkCursorPlana = 0;
  size_t m_closeTalkCursorArona = 0;
  size_t m_closeTalkCursorPlana = 0;
  size_t m_workInCursorArona = 0;
  size_t m_workInCursorPlana = 0;

  CameraRect m_roomCam{};
  float m_roomMvp[16]{};
};

}  // namespace ba
