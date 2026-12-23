#pragma once

#include "core/CharacterConfig.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>

struct ImFont;

namespace ba {

class AudioEngine;
class ClickFxD3D11;
class PostProcessD3D11;
class SpineCharacter;
class TouchPhysics;
class VfxLayersD3D11;

struct StageViewportRect {
    float logX = 0.0f;
    float logY = 0.0f;
    float logW = 0.0f;
    float logH = 0.0f;
    float physX = 0.0f;
    float physY = 0.0f;
    float physW = 0.0f;
    float physH = 0.0f;
    float sceneW = 0.0f;
    float sceneH = 0.0f;
    bool fitted = false;

    float scaleX() const { return logW / std::max(1.0f, sceneW); }
    float scaleY() const { return logH / std::max(1.0f, sceneH); }

    bool containsWindowPhys(float wx, float wy) const {
        return wx >= physX && wx <= (physX + physW) &&
               wy >= physY && wy <= (physY + physH);
    }
    bool containsWindowLog(float lx, float ly) const {
        return lx >= logX && lx <= (logX + logW) &&
               ly >= logY && ly <= (logY + logH);
    }
    void windowPhysToScenePhys(float wx, float wy, float& sx, float& sy) const {
        sx = (wx - physX) * (sceneW / std::max(1.0f, physW));
        sy = (wy - physY) * (sceneH / std::max(1.0f, physH));
    }
    void windowLogToScenePhys(float lx, float ly, float& sx, float& sy) const {
        sx = (lx - logX) * (sceneW / std::max(1.0f, logW));
        sy = (ly - logY) * (sceneH / std::max(1.0f, logH));
    }
    void scenePhysToWindowLog(float sx, float sy, float& lx, float& ly) const {
        lx = logX + sx * scaleX();
        ly = logY + sy * scaleY();
    }
};

struct DevToolsRuntimeState {
    bool* showHitboxes = nullptr;
    bool* paused = nullptr;
    float* timeScale = nullptr;
    bool* enablePostProcess = nullptr;
    AudioEngine* audio = nullptr;
    TouchPhysics* touchPhysics = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    ImFont* titleFont = nullptr;
    ImFont* monoFont = nullptr;
    StageViewportRect stage{};
};

class DevToolsPanel {
public:
    enum class Tab : int {
        Bones = 0,
        Slots = 1,
        Anims = 2,
        PlayRule = 3,
        Subtitles = 4,
        Bokeh = 5,
        Glitter = 6,
        PostProcess = 7,
        JsonEditor = 8,
        Count = 9
    };

    DevToolsPanel();
    ~DevToolsPanel();

    void shutdown() { releaseMaskTexture(); }

    void draw(bool& open, SpineCharacter& character, PostProcessD3D11& postProcess,
              VfxLayersD3D11& vfxLayers, ClickFxD3D11& clickFx,
              const DevToolsRuntimeState& runtime = {});

    void toggleTab(bool& open, Tab tab, SpineCharacter& character, VfxLayersD3D11& vfxLayers,
                   const DevToolsRuntimeState& runtime);
    void onClose(SpineCharacter& character, VfxLayersD3D11& vfxLayers,
                 const DevToolsRuntimeState& runtime);

    bool isDockedRight() const { return m_dockRight; }
    bool isDrawerExpanded() const { return m_drawerExpanded; }
    float totalDockWidth() const { return 44.0f + (m_drawerExpanded ? m_drawerWidth : 0.0f); }
    bool isTimelineOpen() const { return m_timelineOpen; }
    float timelineHeight() const { return m_timelineOpen ? 76.0f : 0.0f; }
    bool isCanvasToolActive(bool open, const DevToolsRuntimeState& runtime) const;
    bool consumesCanvasWheel(bool open, const DevToolsRuntimeState& runtime) const;

private:
    struct BoneNode {
        std::string name;
        std::string parent;
        std::vector<std::string> children;
    };

    struct SlotInfo {
        int index = 0;
        std::string name;
        std::string attachmentName;
        const char* attachmentType = "-";
        bool isMesh = false;
    };

    struct HitboxDragState {
        bool active = false;
        std::string key;
        int mode = 0; // 0=move, 1=rotate, 2..9=resize (8 handles)
        float startPhysX = 0.0f;
        float startPhysY = 0.0f;
        float centerPhysX = 0.0f;
        float centerPhysY = 0.0f;
        float origOffX = 0.0f;
        float origOffY = 0.0f;
        float origHalfW = 0.0f;
        float origHalfH = 0.0f;
        float origAngle = 0.0f;
    };

    struct AMPair {
        std::string stem;
        size_t idxA = 0;
        size_t idxM = 0;
    };

    // Sync & character lifecycle
    void syncCharacterState(const SpineCharacter& character);
    void scanSkeleton(const SpineCharacter& character);
    void autoMapBoneRoles(const SpineCharacter& character, bool overwrite);
    void setBoneRole(const std::string& boneName, const std::string& role, SpineCharacter& character);
    void syncBoneRolesToConfig(SpineCharacter& character);
    void expandBoneAncestors(const std::string& boneName);
    void setStatus(const std::string& msg, bool isError = false);

    // Mask preview texture
    void releaseMaskTexture();
    bool ensureMaskTexture(ID3D11Device* device, ID3D11DeviceContext* ctx,
                           const std::array<uint8_t, 160 * 90>& grid, bool isBokeh, int phaseIdx);

    // Canvas overlays & interaction
    void drawCanvasOverlays(bool open, SpineCharacter& character, VfxLayersD3D11& vfxLayers,
                            const DevToolsRuntimeState& runtime);
    void drawAndEditHitboxes(SpineCharacter& character, const DevToolsRuntimeState& runtime,
                             const StageViewportRect& stage);
    void drawBonePickerOverlay(SpineCharacter& character, const StageViewportRect& stage);
    void drawHoveredSlotOverlay(const SpineCharacter& character, const StageViewportRect& stage);
    void drawVfxMaskOverlay(bool isBokeh, SpineCharacter& character, VfxLayersD3D11& vfxLayers,
                            const DevToolsRuntimeState& runtime, const StageViewportRect& stage);

    // Shell components
    void drawRail(bool& open, SpineCharacter& character, VfxLayersD3D11& vfxLayers,
                  const DevToolsRuntimeState& runtime);
    void drawDrawerHeader(const SpineCharacter& character);
    void drawDrawerFooter(CharacterConfig& cfg, SpineCharacter& character,
                          PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                          const DevToolsRuntimeState& runtime);
    void drawBottomTimeline(SpineCharacter& character, const DevToolsRuntimeState& runtime);

    // 8 Tabs
    void drawBonesTab(CharacterConfig& cfg, SpineCharacter& character, const DevToolsRuntimeState& runtime);
    void drawSlotsTab(CharacterConfig& cfg, SpineCharacter& character, VfxLayersD3D11& vfxLayers);
    void drawAnimsTab(SpineCharacter& character, PostProcessD3D11& postProcess,
                      VfxLayersD3D11& vfxLayers, const DevToolsRuntimeState& runtime);
    void drawPlayRuleTab(CharacterConfig& cfg);
    void drawSubtitlesTab(CharacterConfig& cfg, SpineCharacter& character, const DevToolsRuntimeState& runtime);
    void drawBokehTab(CharacterConfig& cfg, SpineCharacter& character, VfxLayersD3D11& vfxLayers);
    void drawGlitterTab(CharacterConfig& cfg, SpineCharacter& character, VfxLayersD3D11& vfxLayers);
    void drawPostProcessTab(CharacterConfig& cfg, PostProcessD3D11& postProcess,
                            VfxLayersD3D11& vfxLayers, ClickFxD3D11& clickFx,
                            const DevToolsRuntimeState& runtime);
    void drawJsonEditorTab(CharacterConfig& cfg, SpineCharacter& character,
                           PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                           const DevToolsRuntimeState& runtime);
    void drawJsonEditorBody(CharacterConfig& cfg, SpineCharacter& character,
                            PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                            const DevToolsRuntimeState& runtime, bool inPopup);
    void drawJsonPopoutWindow(CharacterConfig& cfg, SpineCharacter& character,
                              PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                              const DevToolsRuntimeState& runtime);
    void drawExportModal(const CharacterConfig& cfg);

    // Helpers
    void setCanvasZoom(float zoom, SpineCharacter& character, VfxLayersD3D11& vfxLayers);
    void applySlotOverridesLive(CharacterConfig& cfg, SpineCharacter& character);
    void syncEditablePlayRule(const SpineCharacter& character);
    void applyPlayRuleLive(CharacterConfig& cfg);
    void previewSubtitleRow(const CharacterConfig& cfg, size_t idx, bool withAudio,
                            const DevToolsRuntimeState& runtime);
    void swapAMPairsInArray(nlohmann::ordered_json& arr, const std::vector<AMPair>& pairs);
    void swapAllAMPairs(CharacterConfig& cfg);
    void refreshJsonFileList(const CharacterConfig& cfg);
    void loadSelectedJsonFile(const CharacterConfig& cfg);
    void reloadJsonEditorFromDisk(const CharacterConfig& cfg);
    void validateJsonEditorBuffer();

    // Atomic disk serializers
    nlohmann::ordered_json buildInfoEntryJson(const CharacterConfig& cfg) const;
    bool saveInfoJson(const CharacterConfig& cfg, const std::filesystem::path& infoPath, std::string& outErr);
    bool savePlayRuleJson(const CharacterConfig& cfg, std::string& outErr);
    bool saveSubtitlesJson(const CharacterConfig& cfg, std::string& outErr);
    nlohmann::ordered_json buildBokehJsonSnippet(const VfxLayersD3D11& vfx, const nlohmann::ordered_json* existingEntry) const;
    bool saveBokehJson(const CharacterConfig& cfg, const VfxLayersD3D11& vfx, std::string& outErr);
    nlohmann::ordered_json buildGlitterJsonSnippet(const VfxLayersD3D11& vfx, const nlohmann::ordered_json* existingEntry) const;
    bool saveGlitterJson(const CharacterConfig& cfg, const VfxLayersD3D11& vfx, std::string& outErr);
    bool saveEffectsJson(const CharacterConfig& cfg, std::string& outErr);
    bool saveAndApplyRawJson(CharacterConfig& cfg, SpineCharacter& character,
                             PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                             const DevToolsRuntimeState& runtime, std::string& outErr);
    bool exportToWeb(const CharacterConfig& cfg);

    // Character tracking
    std::filesystem::path m_loadedRootDir;
    const void* m_loadedSkeletonData = nullptr;
    PostProcessParams m_initialPostProcess;

    // Dock shell state (DevBonePicker.vue)
    Tab m_activeTab = Tab::Bones;
    Tab m_prevTab = Tab::Bones;
    bool m_dockRight = false;
    bool m_drawerExpanded = true;
    float m_drawerWidth = 380.0f;
    bool m_resizing = false;
    bool m_timelineOpen = true;
    int m_timelineTrack = 0;
    bool m_timelineLoop = true;
    bool m_pureMode = false;
    bool m_editingTimelineTime = false;
    float m_timelineManualSec = 0.0f;
    float m_canvasZoom = 1.0f;
    std::string m_statusMsg;
    bool m_statusIsError = false;
    float m_statusTimer = 0.0f;

    // Bones & Hitboxes
    bool m_pickMode = false;
    char m_boneSearch[128]{};
    std::vector<std::string> m_boneOrder;
    std::unordered_map<std::string, BoneNode> m_boneNodes;
    std::vector<std::string> m_rootBones;
    std::unordered_map<std::string, std::string> m_roleMap;
    std::unordered_map<std::string, std::string> m_controlMap;
    std::unordered_set<std::string> m_collapsedBones;
    std::string m_hoveredBone;
    std::string m_selectedBone;
    bool m_scrollToSelectedBone = false;
    std::vector<std::string> m_talkAnims;
    bool m_hasPat2Anims = false;
    bool m_hasPinchAnims = false;
    char m_pat1FollowBuf[128]{};
    char m_pat2FollowBuf[128]{};
    HitboxDragState m_hitboxDrag;
    std::string m_hoveredHitbox;

    // Slots
    std::vector<SlotInfo> m_slots;
    char m_slotSearch[128]{};
    int m_slotFilter = 0; // 0=All, 1=Mesh, 2=FX_*, 3=Overridden
    char m_newPattern[128]{};
    std::unordered_set<std::string> m_selectedSlots;
    int m_lastSelectedSlotIdx = -1;
    float m_batchAlpha = 1.0f;
    std::string m_hoveredSlot;
    std::string m_expandedSlotRule;

    // Animations
    char m_animSearch[128]{};
    int m_animFilter = 0; // 0=All, 1=Unmapped, 2=Mapped
    int m_animTrack = 0;
    bool m_animLoop = true;

    // PlayRule
    nlohmann::ordered_json m_editablePlayRule = nlohmann::ordered_json::object();

    // Subtitles
    bool m_subPinned = false;
    int m_lastSubIdx = -1;

    // Bokeh & Glitter
    int m_bokehPhase = 0;
    int m_bokehPhaseLock = -1; // -1=Auto, 0/1/2
    bool m_bokehShowMask = true;
    bool m_bokehShowBounds = false;
    int m_bokehBrushMode = 0; // 0=Paint, 1=Erase
    float m_bokehBrushSize = 10.0f;
    int m_bokehManualMode = 0; // 0=Off, 1=Place, 2=Delete
    bool m_bokehMaskDragging = false;
    bool m_bokehDragErase = false;

    int m_glitterPhase = 0;
    int m_glitterPhaseLock = -1;
    bool m_glitterShowMask = true;
    int m_glitterBrushMode = 0;
    float m_glitterBrushSize = 10.0f;
    bool m_glitterMaskDragging = false;
    bool m_glitterDragErase = false;

    // Lazy 160x90 RGBA mask overlay texture
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_maskTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_maskSrv;
    bool m_maskTexDirty = true;
    bool m_maskTexIsBokeh = true;
    int m_maskTexPhase = -1;

    // Raw JSON editor
    std::vector<std::string> m_jsonFiles;
    int m_jsonSelectedIdx = -1;
    std::string m_jsonLoadedRelPath;
    std::string m_jsonEditorText;
    bool m_jsonValid = true;
    bool m_jsonDirty = false;
    std::string m_jsonErrorMsg;
    float m_jsonFontScale = 1.30f;
    bool m_jsonPopoutOpen = false;

    // Export modal
    bool m_openExportModal = false;
    char m_exportDir[512]{};
    bool m_syncAssets = false;
};

} // namespace ba
