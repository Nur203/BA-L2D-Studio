<script setup>
import { ref, reactive, computed, nextTick, onMounted, onUnmounted, watch } from "vue";
import { createUnityPostProcessController } from "./js/unityPostProcess.js";
import { clamp, loadJsonCached } from "./js/effectUtils.js";
import { updateWorldTransformSafe, findBoneCaseInsensitive } from "./js/spineUtils.js";
import { createSoftMaskRenderer } from "./js/softMaskRenderer.js";
import { createCameraMaskLag } from "./js/cameraMaskLag.js";
import { createTouchPhysics } from "./js/touchPhysics.js";
import { CharacterObject } from "./js/CharacterObject.js";
import { useSubtitles } from "./composables/useSubtitles.js";
import { useHitboxEditor } from "./composables/useHitboxEditor.js";
import { useBaClickFx } from "./composables/useBaClickFx.js";
import { useWallpaperBridge } from "./composables/useWallpaperBridge.js";
import { useDevTools, onDevJsonUpdate } from "./composables/useDevTools.js";
import BokehLayer from "./components/BokehLayer.vue";
import GlitterLayer from "./components/GlitterLayer.vue";

const props = defineProps(["currentPlay"]);

const canvasRef = ref(null);
const bokehLayerRef = ref(null);
const glitterLayerRef = ref(null);
let gl = null;
let shader = null;
let batcher = null;
let skeletonRenderer = null;
let assetManager = null;
let animationFrameId = null;
let lastFrameTime = 0;
let lastRenderTime = 0;
let targetFps = 0;
let isContextLost = false;
let renderScale = 1;
let postController = null;
const softMaskRenderer = createSoftMaskRenderer(() => ({
  gl,
  shader,
  batcher,
  skeletonRenderer,
  postController,
}));
const ppMasterEnabled = ref(true);
const syncPostProcessToggles = () => {
  const eco = Boolean(userConfig.ecoMode);
  postController?.setEffectToggles?.({
    chromaticAberration: eco ? false : userConfig.ppChromaticAberration,
    colorAdjustments: userConfig.ppColorAdjustments,
    depthOfField: eco ? false : userConfig.ppDepthOfField,
    liftGammaGain: userConfig.ppLiftGammaGain,
    paniniProjection: userConfig.ppPaniniProjection,
    linearColorSpace: userConfig.ppLinearColorSpace,
    hdrBuffer: eco ? false : userConfig.ppHdrBuffer,
    msaa: !eco,
  });
};
const baFxCanvasRef = ref(null);

// State yang dikirim ke BokehLayer.vue & GlitterLayer.vue (non-reactive plain object to avoid 60 Hz Vue updates)
const bokehElapsedTime = { value: 0 };
let lastIntroCutIdx = -1;
let firedFinalCutPost = false;
let prevBokehTime = 0;
const bokehDebugScale = ref(1);
const fxViewport = { width: 1, height: 1 };
const activeCharSid = ref("default");
const activeCharInfo = ref({});
const activeBokehConfig = ref({});
const activeGlitterConfig = ref({});

const touchPhysics = createTouchPhysics(() => ({
  getActiveCharacter: () => activeCharacter,
  getCanvas: () => canvasRef.value,
  getViewportSize: () => ({
    width: windowOriginalWidth,
    height: windowOriginalHeight,
  }),
  getDisableTouchEvent: () => disableTouchEvent,
  setDisableTouchEvent: (v) => {
    disableTouchEvent = v;
  },
  isEditMode: () => userConfig.editMode,
  isDevPureMode: () => isDevPureMode(),
}));
let infoMap = null;
let bokehConfigMap = {};
let glitterConfigMap = {};
const resolveEffectConfig = (map, sid) =>
  map?.[sid] || map?.[String(sid)] || map?.default || {};
const syncActiveEffectConfigs = (sid) => {
  activeBokehConfig.value = resolveEffectConfig(bokehConfigMap, sid);
  activeGlitterConfig.value = resolveEffectConfig(glitterConfigMap, sid);
};
let disableTouchEvent = true;
let activeCharacter = null;
let characterLoadToken = 0;
let playRule = null;
let windowOriginalWidth = window.innerWidth;
let windowOriginalHeight = window.innerHeight;
const computeRefScale = (w, h) => clamp(Math.min(w / 1920, h / 1080), 0.5, 2.0);
const viewportRefScale = ref(computeRefScale(windowOriginalWidth, windowOriginalHeight));
const viewportSizeRef = reactive({
  width: windowOriginalWidth,
  height: windowOriginalHeight,
});
const devViewportInsets = reactive({ left: 0, right: 0, bottom: 0 });
const activeFxDebug = ref(null);
const onDevViewportInsets = (insets) => {
  devViewportInsets.left = Number(insets?.left) || 0;
  devViewportInsets.right = Number(insets?.right) || 0;
  devViewportInsets.bottom = Number(insets?.bottom) || 0;
  nextTick(() => {
    resizeBaClickFx();
    syncEditBoxes();
  });
};
const hasDevInsets = computed(
  () =>
    IS_DEV &&
    (devViewportInsets.left > 0 ||
      devViewportInsets.right > 0 ||
      devViewportInsets.bottom > 0),
);
const devStageStyle = computed(() => {
  if (!hasDevInsets.value) return undefined;
  const winW = Math.max(1, viewportSizeRef.width);
  const winH = Math.max(1, viewportSizeRef.height);
  const availW = Math.max(1, winW - devViewportInsets.left - devViewportInsets.right);
  const availH = Math.max(1, winH - devViewportInsets.bottom);
  const scale = Math.min(availW / winW, availH / winH);
  const stageW = Math.max(1, Math.round(winW * scale));
  const stageH = Math.max(1, Math.round(winH * scale));
  const left = Math.round(devViewportInsets.left + (availW - stageW) / 2);
  const top = Math.round((availH - stageH) / 2);
  return {
    left: `${left}px`,
    top: `${top}px`,
    width: `${stageW}px`,
    height: `${stageH}px`,
  };
});
const devOverlayScaleStyle = computed(() => {
  if (!hasDevInsets.value) return undefined;
  const winW = Math.max(1, viewportSizeRef.width);
  const winH = Math.max(1, viewportSizeRef.height);
  const availW = Math.max(1, winW - devViewportInsets.left - devViewportInsets.right);
  const availH = Math.max(1, winH - devViewportInsets.bottom);
  const scale = Math.min(availW / winW, availH / winH);
  return {
    width: `${winW}px`,
    height: `${winH}px`,
    transform: `scale(${scale})`,
    transformOrigin: "top left",
  };
});
const devHitboxPillStyle = computed(() => {
  if (!hasDevInsets.value) return undefined;
  return {
    left: `${devViewportInsets.left + 8}px`,
    bottom: `${devViewportInsets.bottom > 0 ? devViewportInsets.bottom + 8 : 42}px`,
  };
});
const effectArea = ref(null);
const fpsHudRef = ref(null);
let fpsFrameCount = 0;
let fpsSampleStart = 0;
const voiceRegion = "jp";

let isTabHidden = document.hidden;
let isWpPaused = false;
let wasEffectivelyPaused = isTabHidden;
const isEffectivelyPaused = () => isTabHidden || isWpPaused || isContextLost;
const isPaused = ref(isEffectivelyPaused());
let currentTalkAnim = "";
let talkSessionCounter = 0;

const DEFAULT_USER_CONFIG = {
  ecoMode: false,
  showFps: false,
  editMode: false,
  debugShowDragArea: false,
  skipIntro: false,
  bgmVolume: 0.1,
  voiceVolume: 0.3,
  l2dScale: 0.8,
  l2dOffsetX: 0,
  l2dOffsetY: 50,
  subtitleShow: true,
  subtitleDisplayMode: "bubble",
  bubbleTail: "auto",
  bubbleOffsetX: 0,
  bubbleOffsetY: 0,
  subtitleSize: 30,
  subtitlePosX: 4.5,
  subtitlePosY: 11,
  subtitleColor: "rgb(245, 245, 247)",
  baClickFx: true,
  baClickFxClick: true,
  baClickFxTrail: true,
  bokehShow: true,
  bokehOpacity: 1.0,
  glitterShow: true,
  glitterOpacity: 1.0,
  ppChromaticAberration: true,
  ppColorAdjustments: true,
  ppDepthOfField: true,
  ppLiftGammaGain: true,
  ppPaniniProjection: false,
  ppLinearColorSpace: true,
  ppHdrBuffer: true,
};

const maskLagOffset = reactive({
  x: 0,
  y: 0,
  scale: 1,
});

const cameraMaskLag = createCameraMaskLag(() => ({
  getActiveCharacter: () => activeCharacter,
  getCanvas: () => canvasRef.value,
  getL2dScale: () =>
    (userConfig.l2dScale || DEFAULT_USER_CONFIG.l2dScale) *
    (import.meta.env.DEV && devCanvasZoom ? devCanvasZoom.value : 1),
  getViewportSize: () => ({
    width: windowOriginalWidth,
    height: windowOriginalHeight,
  }),
  getRenderScale: () => renderScale,
  setMaskLagOffset: (x, y, scale) => {
    if (maskLagOffset.x !== x) maskLagOffset.x = x;
    if (maskLagOffset.y !== y) maskLagOffset.y = y;
    if (maskLagOffset.scale !== scale) maskLagOffset.scale = scale;
  },
  getBokehTimeline: () => activeBokehConfig.value?.timeline,
  getBokehElapsedTime: () => bokehElapsedTime.value,
}));

const userConfig = reactive({
  ...DEFAULT_USER_CONFIG,
});

const defaultSubtitlePos = {
  posX: DEFAULT_USER_CONFIG.subtitlePosX,
  posY: DEFAULT_USER_CONFIG.subtitlePosY,
};

const effectFadeAmount = ref(0);

const setEffectFadeAmount = (targetVal) => {
  effectFadeAmount.value = clamp(Number(targetVal) || 0, 0, 1);
};

const getCharacterInfo = (sid) => {
  if (!infoMap) return {};
  if (sid !== undefined && sid !== null && infoMap[sid]) {
    return infoMap[sid];
  }
  return infoMap["default"] || {};
};

const {
  syncBaClickFx,
  ensureBaClickFx,
  initBaClickFx,
  attachBaClickFxListeners,
  disposeBaClickFx,
  resizeBaClickFx,
  setBaClickFxTargetFps,
} = useBaClickFx({
  baFxCanvasRef,
  userConfig,
  isEffectivelyPaused,
});

const {
  IS_DEV,
  DevBonePicker,
  DevHitboxToggle,
  devSpineRef,
  devPlayRuleRef,
  devSubtitlesRef,
  devHitboxEdit,
  devCanvasZoom,
  isDevPureMode,
  onDevSlotOverridesUpdate,
  devControls,
  attachDevListeners,
  clearDevCharacterRefs,
  disposeDevTools,
} = useDevTools({
  getActiveCharacter: () => activeCharacter,
  userConfig,
  DEFAULT_USER_CONFIG,
  activeCharSid,
  voiceRegion,
  previewSubtitle: (opts) => previewSubtitle(opts),
  applyEditModeState: (v) => applyEditModeState(v),
  touchPhysics,
  setDisableTouchEvent: (v) => {
    disableTouchEvent = v;
  },
  getCurrentTalkAnim: () => currentTalkAnim,
  getPostProcessState: () => ({
    enabled: ppMasterEnabled.value,
    chromaticAberration: Boolean(userConfig.ppChromaticAberration),
    colorAdjustments: Boolean(userConfig.ppColorAdjustments),
    depthOfField: Boolean(userConfig.ppDepthOfField),
    liftGammaGain: Boolean(userConfig.ppLiftGammaGain),
    paniniProjection: Boolean(userConfig.ppPaniniProjection),
    linearColorSpace: Boolean(userConfig.ppLinearColorSpace),
    hdrBuffer: Boolean(userConfig.ppHdrBuffer),
    hdrActive: Boolean(postController?.isHdr?.()),
  }),
  setPostProcessState: (patch = {}) => {
    if ("enabled" in patch) ppMasterEnabled.value = Boolean(patch.enabled);
    if ("chromaticAberration" in patch)
      userConfig.ppChromaticAberration = Boolean(patch.chromaticAberration);
    if ("colorAdjustments" in patch)
      userConfig.ppColorAdjustments = Boolean(patch.colorAdjustments);
    if ("depthOfField" in patch)
      userConfig.ppDepthOfField = Boolean(patch.depthOfField);
    if ("liftGammaGain" in patch)
      userConfig.ppLiftGammaGain = Boolean(patch.liftGammaGain);
    if ("paniniProjection" in patch)
      userConfig.ppPaniniProjection = Boolean(patch.paniniProjection);
    if ("linearColorSpace" in patch)
      userConfig.ppLinearColorSpace = Boolean(patch.linearColorSpace);
    if ("hdrBuffer" in patch)
      userConfig.ppHdrBuffer = Boolean(patch.hdrBuffer);
    syncPostProcessToggles();
    return {
      enabled: ppMasterEnabled.value,
      chromaticAberration: Boolean(userConfig.ppChromaticAberration),
      colorAdjustments: Boolean(userConfig.ppColorAdjustments),
      depthOfField: Boolean(userConfig.ppDepthOfField),
      liftGammaGain: Boolean(userConfig.ppLiftGammaGain),
      paniniProjection: Boolean(userConfig.ppPaniniProjection),
      linearColorSpace: Boolean(userConfig.ppLinearColorSpace),
      hdrBuffer: Boolean(userConfig.ppHdrBuffer),
      hdrActive: Boolean(postController?.isHdr?.()),
    };
  },
  getPostProcessParams: () => postController?.getEffectParams?.() || null,
  setPostProcessParams: (patch) =>
    postController?.setEffectParams?.(patch) || null,
  resetPostProcessParams: () =>
    postController?.resetEffectParams?.() || null,
  getPostProcessJsonFiles: () =>
    postController?.buildEffectJsonFiles?.() || {},
});

const {
  editBoxes,
  editStatusText,
  loadSavedLayout,
  resetCharacterLayout,
  copyBoundsConfig,
  saveBoundsConfig,
  syncEditBoxes,
  onEditPointerDown,
  onEditHitboxWheel,
  applyEditModeState,
  disposeHitboxEditor,
} = useHitboxEditor({
  getActiveCharacter: () => activeCharacter,
  getCanvas: () => canvasRef.value,
  userConfig,
  getViewportSize: () => ({
    width: windowOriginalWidth,
    height: windowOriginalHeight,
  }),
  setDisableTouchEvent: (v) => {
    disableTouchEvent = v;
  },
  devHitboxEdit,
  getCurrentTalkAnim: () => currentTalkAnim,
  syncBaClickFx,
  defaultSubtitlePos,
});

const {
  subtitleWrapperStyle,
  subtitleTextStyle,
  displayedSubtitleLines,
  bubbleDisplayText,
  triggerBubblePreview,
  clearBubblePreview,
  setSubtitleList,
  getSubtitleList,
  showSubtitle,
  findSubtitleEntry,
  clearSubtitle,
  pauseSubtitleTimer,
  resumeSubtitleTimer,
  beginSubtitleSession,
  endSubtitleSession,
  previewSubtitle,
  disposeSubtitles,
} = useSubtitles({
  userConfig,
  viewportRefScale,
  isEffectivelyPaused,
  getActiveCharacter: () => activeCharacter,
  getCurrentTalkAnim: () => currentTalkAnim,
  getTalkSessionCounter: () => talkSessionCounter,
});

const characterAnchorRev = ref(0);

const bubbleLayout = computed(() => {
  void characterAnchorRev.value;
  const vpW = Math.max(1, viewportSizeRef.width || windowOriginalWidth || 1280);
  const vpH = Math.max(1, viewportSizeRef.height || windowOriginalHeight || 720);
  const refScale = vpH / 1080;
  const sc = clamp(refScale, 0.75, 2.0);
  const tailOverride = userConfig.bubbleTail || "auto";
  const offX = clamp(Number(userConfig.bubbleOffsetX) || 0, -600, 600);
  const offY = clamp(Number(userConfig.bubbleOffsetY) || 0, -400, 400);

  let hasFace = false;
  let faceX = vpW * 0.5;
  let faceY = vpH * 0.45;
  let faceHalfW = vpW * 0.11;

  const isOnScreen = (sx, sy) =>
    Number.isFinite(sx) &&
    Number.isFinite(sy) &&
    sx >= vpW * 0.04 &&
    sx <= vpW * 0.96 &&
    sy >= vpH * 0.04 &&
    sy <= vpH * 0.92;

  const student = activeCharacter?.spineStudent;
  if (student && student.skeleton) {
    const l2dOffX = userConfig.l2dOffsetX ?? DEFAULT_USER_CONFIG.l2dOffsetX;
    const l2dOffY = userConfig.l2dOffsetY ?? DEFAULT_USER_CONFIG.l2dOffsetY;
    const localCX = student.localCenterX || 0;
    const localCY = student.localCenterY || 0;
    const cssScale = student.cssScale || 1;

    const staticWorldToScreen = (wx, wy) => ({
      x: vpW * 0.5 + l2dOffX + (wx - localCX) * cssScale,
      y: vpH * 0.5 + l2dOffY - (wy - localCY) * cssScale,
    });

    // Tier 1: static rest-pose touchBoneMap face/head bones
    const boneMap = activeCharacter.touchBoneMap || {};
    const priorityKeys = ["look", "cheek", "chin", "pat1", "pat", "pat2", "talk"];
    for (const key of priorityKeys) {
      const entry = boneMap[key];
      if (!entry || !entry.bone) continue;
      const pt = staticWorldToScreen(entry.initialWorldX, entry.initialWorldY);
      if (isOnScreen(pt.x, pt.y)) {
        hasFace = true;
        faceX = pt.x;
        faceY = pt.y + (key === "pat1" || key === "pat" || key === "pat2" ? vpH * 0.06 : 0);
        break;
      }
    }

    // Tier 2: slot bounding box for eye/mouth/face/cheek/brow -> head
    if (!hasFace && Array.isArray(student.skeleton.drawOrder)) {
      const scanSlots = (faceOnly) => {
        let minX = Infinity;
        let maxX = -Infinity;
        let minY = Infinity;
        let maxY = -Infinity;
        let count = 0;
        for (const slot of student.skeleton.drawOrder) {
          if (!slot || (slot.color && slot.color.a <= 0.01)) continue;
          const att = slot.getAttachment?.();
          if (!att) continue;
          const sname = String(slot.data?.name || "").toLowerCase();
          const isFaceSlot =
            sname.includes("eye") ||
            sname.includes("mouth") ||
            sname.includes("face") ||
            sname.includes("cheek") ||
            sname.includes("brow");
          const isHeadSlot = isFaceSlot || sname.includes("head");
          if (faceOnly ? !isFaceSlot : !isHeadSlot) continue;

          let verts = null;
          if (typeof spine !== "undefined" && att instanceof spine.RegionAttachment) {
            verts = new Float32Array(8);
            att.computeWorldVertices(slot, verts, 0, 2);
          } else if (typeof spine !== "undefined" && att instanceof spine.MeshAttachment) {
            const n = att.worldVerticesLength || 0;
            if (n >= 4) {
              verts = new Float32Array(n);
              att.computeWorldVertices(slot, 0, n, verts, 0, 2);
            }
          }
          if (!verts) continue;
          for (let i = 0; i + 1 < verts.length; i += 2) {
            const pt = staticWorldToScreen(verts[i], verts[i + 1]);
            if (Number.isFinite(pt.x) && Number.isFinite(pt.y)) {
              if (pt.x < minX) minX = pt.x;
              if (pt.x > maxX) maxX = pt.x;
              if (pt.y < minY) minY = pt.y;
              if (pt.y > maxY) maxY = pt.y;
              count += 1;
            }
          }
        }
        if (count > 0) {
          const cx = (minX + maxX) * 0.5;
          const cy = (minY + maxY) * 0.5;
          if (isOnScreen(cx, cy)) {
            faceX = cx;
            faceY = cy;
            faceHalfW = Math.max(faceHalfW, (maxX - minX) * 0.5);
            return true;
          }
        }
        return false;
      };
      hasFace = scanSlots(true) || scanSlots(false);
    }
  }

  // Tier 3: apply tailOverride or open-side selection + user offsets
  const halfClear = clamp(
    faceHalfW * 1.15,
    Math.max(110 * sc, vpW * 0.09),
    vpW * 0.20,
  );
  const baseFaceY = clamp(faceY - vpH * 0.02, vpH * 0.14, vpH * 0.78);
  let baseX = vpW * 0.5;
  let baseY = vpH * 0.80;
  let tail = "none";

  if (tailOverride === "left") {
    tail = "left";
    baseX = hasFace ? faceX + halfClear : vpW * 0.5;
    baseY = hasFace ? baseFaceY : vpH * 0.80;
  } else if (tailOverride === "right") {
    tail = "right";
    baseX = hasFace ? faceX - halfClear : vpW * 0.5;
    baseY = hasFace ? baseFaceY : vpH * 0.80;
  } else if (tailOverride === "none") {
    tail = "none";
    baseX = hasFace ? faceX : vpW * 0.5;
    baseY = hasFace ? baseFaceY : vpH * 0.80;
  } else if (hasFace) {
    const minRoom = 220 * sc;
    const rightAnchorX = faceX + halfClear;
    const leftAnchorX = faceX - halfClear;
    const rightFits = vpW - rightAnchorX >= minRoom;
    const leftFits = leftAnchorX >= minRoom;
    const preferRight = faceX < vpW * 0.48;
    let bx = vpW * 0.5;
    if (preferRight && rightFits) {
      tail = "left";
      bx = rightAnchorX;
    } else if (!preferRight && leftFits) {
      tail = "right";
      bx = leftAnchorX;
    } else if (rightFits) {
      tail = "left";
      bx = rightAnchorX;
    } else if (leftFits) {
      tail = "right";
      bx = leftAnchorX;
    }
    if (tail !== "none") {
      baseX = clamp(bx, 24 * sc, vpW - 24 * sc);
      baseY = baseFaceY;
    }
  }

  const pad = 16 * sc;
  const x = clamp(baseX + offX * refScale, pad, Math.max(pad, vpW - pad));
  const y = clamp(baseY + offY * refScale, pad, Math.max(pad, vpH - pad));
  const transform =
    tail === "left"
      ? "translate(0, -50%)"
      : tail === "right"
        ? "translate(-100%, -50%)"
        : "translate(-50%, -50%)";

  return {
    tail,
    style: {
      left: `${x.toFixed(1)}px`,
      top: `${y.toFixed(1)}px`,
      transform,
      "--bubble-sc": String(sc),
    },
  };
});

const stopRenderLoop = () => {
  if (animationFrameId !== null) {
    cancelAnimationFrame(animationFrameId);
    animationFrameId = null;
  }
};

const startRenderLoop = () => {
  if (
    animationFrameId !== null ||
    isUnmounted ||
    isContextLost ||
    isEffectivelyPaused() ||
    !gl ||
    !shader ||
    !batcher ||
    !skeletonRenderer ||
    gl.isContextLost?.()
  ) {
    return;
  }
  animationFrameId = requestAnimationFrame(renderLoop);
};

const syncPauseState = () => {
  const paused = isEffectivelyPaused();
  if (paused === wasEffectivelyPaused) return;
  wasEffectivelyPaused = paused;
  isPaused.value = paused;
  lastFrameTime = 0;
  lastRenderTime = 0;
  postController?.setPaused?.(paused);
  if (paused) {
    stopRenderLoop();
    fpsFrameCount = 0;
    fpsSampleStart = 0;
    touchPhysics.endTouchInteraction();
    touchPhysics.resetTouchState();
    activeCharacter?.pauseActiveVoice();
    activeCharacter?.pauseBgm?.();
    if (activeCharacter) {
      clearTimeout(activeCharacter.idleRTimer);
      activeCharacter.idleRTimer = null;
    }
    pauseSubtitleTimer();
  } else {
    activeCharacter?.resumeActiveVoice();
    activeCharacter?.resumeBgm?.();
    if (
      activeCharacter?.hasStartedIdle &&
      !activeCharacter.isIdleRPlaying &&
      !currentTalkAnim &&
      !touchPhysics.getState().isDragging
    ) {
      activeCharacter.startIdleRTimer();
    }
    resumeSubtitleTimer();
    startRenderLoop();
  }
  syncBaClickFx();
};

const characterObjectDeps = {
  DEFAULT_USER_CONFIG,
  userConfig,
  effectArea,
  effectFadeAmount,
  activeCharSid,
  activeCharInfo,
  bokehElapsedTime,
  canvasRef,
  voiceRegion,
  cameraMaskLag,
  touchPhysics,
  getGl: () => gl,
  getAssetManager: () => assetManager,
  getPostController: () => postController,
  getPlayRule: () => playRule,
  getViewportSize: () => ({
    width: windowOriginalWidth,
    height: windowOriginalHeight,
  }),
  getRenderScale: () => renderScale,
  getDevCanvasZoom: () =>
    import.meta.env.DEV && devCanvasZoom ? devCanvasZoom.value : 1,
  isDevPureMode,
  getDisableTouchEvent: () => disableTouchEvent,
  setDisableTouchEvent: (v) => {
    disableTouchEvent = v;
  },
  getCurrentTalkAnim: () => currentTalkAnim,
  setCurrentTalkAnim: (v) => {
    currentTalkAnim = v;
  },
  getTalkSessionCounter: () => talkSessionCounter,
  nextTalkSessionCounter: () => ++talkSessionCounter,
  isEffectivelyPaused,
  getCharacterInfo,
  syncActiveEffectConfigs,
  jumpEffectsToAfterZoom: () => {
    const bokehEnd = Number(
      activeBokehConfig.value?.timeline?.zoomEnd ??
        activeCharInfo.value?.bokehTimeline?.zoomEnd ??
        15.5,
    );
    const glitterEnd = Number(
      activeGlitterConfig.value?.timeline?.zoomEnd ??
        activeCharInfo.value?.glitterTimeline?.zoomEnd ??
        15.5,
    );
    const targetEnd = Math.max(
      Number.isFinite(bokehEnd) ? bokehEnd : 15.5,
      Number.isFinite(glitterEnd) ? glitterEnd : 15.5,
    );
    if (bokehElapsedTime.value < targetEnd + 0.01) {
      bokehElapsedTime.value = targetEnd + 0.01;
    }
  },
  setEffectFadeAmount,
  loadSavedLayout,
  syncEditBoxes,
  clearSubtitle,
  showSubtitle,
  findSubtitleEntry,
  beginSubtitleSession,
  endSubtitleSession,
};


const loadActiveCharacter = async (playConfig) => {
  const loadToken = ++characterLoadToken;
  if (activeCharacter) {
    activeCharacter.destroy();
    activeCharacter = null;
    window.activeCharacter = null;
    if (import.meta.env.DEV) {
      devSpineRef.value = null;
      devPlayRuleRef.value = null;
      devSubtitlesRef.value = [];
    }
  }
  if (postController) {
    postController.destroy();
    postController = null;
  }
  if (assetManager) {
    if (gl && !gl.isContextLost?.()) assetManager.dispose?.();
    assetManager = null;
  }
  if (gl && !gl.isContextLost?.()) {
    assetManager = new spine.AssetManager(gl);
  }
  if (!playConfig) return;

  const canvas = canvasRef.value;
  const charInfo = getCharacterInfo(playConfig.sid);
  bokehElapsedTime.value = 0;
  lastIntroCutIdx = -1;
  firedFinalCutPost = false;
  prevBokehTime = 0;
  cameraMaskLag.reset();
  const resolvedSid = charInfo?.sid || playConfig.sid || "default";
  activeCharSid.value = resolvedSid;
  activeCharInfo.value = charInfo;
  syncActiveEffectConfigs(resolvedSid);

  const nextCharacter = new CharacterObject(playConfig, characterObjectDeps);
  activeCharacter = nextCharacter;
  window.activeCharacter = activeCharacter;

  const shouldCreatePost =
    gl &&
    canvas &&
    Array.isArray(charInfo.postProcessFiles) &&
    charInfo.postProcessFiles.length > 0;

  let postResult = { status: "fulfilled", value: null };
  let initResult = { status: "rejected", reason: null };
  try {
    [postResult, initResult] = await Promise.allSettled([
      shouldCreatePost
        ? createUnityPostProcessController(
            charInfo.postProcessFiles,
            gl,
            canvas.width,
            canvas.height,
          ).catch((err) => {
            console.warn("[postProcess]", err);
            return null;
          })
        : Promise.resolve(null),
      nextCharacter.spineInit(),
    ]);
  } catch (err) {
    initResult = { status: "rejected", reason: err };
  }

  const createdPost = postResult.status === "fulfilled" ? postResult.value : null;

  if (
    initResult.status === "rejected" ||
    loadToken !== characterLoadToken ||
    activeCharacter !== nextCharacter ||
    isUnmounted ||
    isContextLost
  ) {
    if (initResult.status === "rejected") {
      console.warn("[spineInit]", initResult.reason);
    }
    createdPost?.destroy();
    nextCharacter.destroy();
    if (activeCharacter === nextCharacter) {
      activeCharacter = null;
      window.activeCharacter = null;
      clearDevCharacterRefs();
    }
    return;
  }

  postController = createdPost;
  if (canvas) postController?.resize(canvas.width, canvas.height);
  syncPostProcessToggles();
  postController?.setPaused?.(isEffectivelyPaused());

  if (import.meta.env.DEV) {
    devSpineRef.value = nextCharacter.spineStudent;
    devPlayRuleRef.value = nextCharacter.playRule || {};
    const sidKey = String(nextCharacter.sid ?? "default");
    const loadedSubs = getSubtitleList();
    devSubtitlesRef.value = Array.isArray(loadedSubs)
      ? loadedSubs
      : loadedSubs?.[sidKey] || loadedSubs?.default || [];
  }
  if (userConfig.debugShowDragArea || userConfig.editMode) {
    disableTouchEvent = userConfig.editMode;
  } else {
    disableTouchEvent = true;
    touchPhysics.resetTouchState();
  }
  nextCharacter.begin();
  characterAnchorRev.value += 1;
  syncPauseState();
};

const fetchData = async () => {
  const [
    loadedPlayRule,
    loadedInfoMap,
    loadedSubtitles,
    loadedBokehMap,
    loadedGlitterMap,
  ] = await Promise.all([
    loadJsonCached("./playRule.json"),
    loadJsonCached("./info.json"),
    loadJsonCached("./subtitles.json").catch(() => ({})),
    loadJsonCached("./bokeh.json").catch(() => ({})),
    loadJsonCached("./glitter.json").catch(() => ({})),
  ]);
  playRule = loadedPlayRule;
  infoMap = loadedInfoMap;
  setSubtitleList(loadedSubtitles);
  bokehConfigMap = loadedBokehMap || {};
  glitterConfigMap = loadedGlitterMap || {};
};

const runSharedFxPasses = (fn) => {
  if (typeof gl.bindVertexArray === "function") gl.bindVertexArray(null);
  gl.blendEquationSeparate(gl.FUNC_ADD, gl.FUNC_ADD);
  fn();
  gl.disable(gl.BLEND);
};

const renderLoop = (now) => {
  if (
    isContextLost ||
    isEffectivelyPaused() ||
    !gl ||
    !shader ||
    !batcher ||
    !skeletonRenderer ||
    gl.isContextLost?.()
  ) {
    animationFrameId = null;
    lastFrameTime = 0;
    lastRenderTime = 0;
    fpsFrameCount = 0;
    fpsSampleStart = 0;
    return;
  }
  animationFrameId = requestAnimationFrame(renderLoop);

  if (targetFps > 0) {
    const minFrameMs = 1000 / targetFps;
    if (!lastRenderTime) {
      lastRenderTime = now;
    } else {
      const elapsedSinceRender = now - lastRenderTime;
      if (elapsedSinceRender < minFrameMs - 0.5) return;
      lastRenderTime =
        elapsedSinceRender > minFrameMs * 2
          ? now
          : lastRenderTime + minFrameMs;
    }
  }

  if (fpsHudRef.value) {
    if (!fpsSampleStart) fpsSampleStart = now;
    fpsFrameCount += 1;
    const elapsed = now - fpsSampleStart;
    if (elapsed >= 250) {
      const fps = (fpsFrameCount * 1000) / elapsed;
      const ms = elapsed / fpsFrameCount;
      const mode = postController?.getHdrLabel?.() || (postController?.isHdr?.() ? "HDR 16F" : "8-bit");
      const cs = userConfig.ppLinearColorSpace ? "Linear" : "sRGB";
      const cap = targetFps > 0 ? ` · cap ${targetFps}` : "";
      const ecoTag = userConfig.ecoMode ? " · Eco" : "";
      fpsHudRef.value.textContent = `${Math.round(fps)} FPS · ${ms.toFixed(1)} ms${cap} · ${mode} · ${cs}${ecoTag}`;
      fpsFrameCount = 0;
      fpsSampleStart = now;
    }
  } else if (fpsSampleStart) {
    fpsFrameCount = 0;
    fpsSampleStart = 0;
  }

  const maxDelta =
    targetFps > 0 ? Math.min(0.5, Math.max(0.1, (1000 / targetFps / 1000) * 1.5)) : 0.1;
  const delta = lastFrameTime ? Math.min((now - lastFrameTime) / 1000, maxDelta) : 0;
  lastFrameTime = now;

  bokehElapsedTime.value += delta;

  const canvas = canvasRef.value;
  const canvasW = canvas ? canvas.width : windowOriginalWidth * renderScale;
  const canvasH = canvas ? canvas.height : windowOriginalHeight * renderScale;
  if (canvasW <= 0 || canvasH <= 0) return;

  const usePostProcess = Boolean(
    ppMasterEnabled.value && postController && !postController.isBypassed(),
  );
  if (bokehElapsedTime.value < prevBokehTime) {
    lastIntroCutIdx = -1;
    firedFinalCutPost = false;
    bokehLayerRef.value?.onIntroCut?.(0);
    glitterLayerRef.value?.onIntroCut?.(0);
  }
  prevBokehTime = bokehElapsedTime.value;
  const introCuts = activeCharInfo.value?.introCuts;
  if (
    Array.isArray(introCuts) &&
    introCuts.length > 0 &&
    activeCharacter &&
    !activeCharacter.hasStartedIdle &&
    !userConfig.skipIntro
  ) {
    const t = bokehElapsedTime.value;
    let cutIdx = introCuts.findIndex((c) => t >= c.start && t < c.end);
    if (cutIdx === -1 && t >= introCuts[introCuts.length - 1].end) {
      cutIdx = introCuts.length;
    }
    if (lastIntroCutIdx !== -1 && cutIdx !== lastIntroCutIdx && cutIdx > lastIntroCutIdx) {
      const nextCutArg = cutIdx >= introCuts.length ? 0 : cutIdx;
      const nextCutSeed = cutIdx < introCuts.length ? introCuts[cutIdx]?.seed : null;
      cameraMaskLag.reset();
      bokehLayerRef.value?.onIntroCut?.(nextCutArg, nextCutSeed);
      glitterLayerRef.value?.onIntroCut?.(nextCutArg, nextCutSeed);
    }
    if (!firedFinalCutPost && cutIdx >= introCuts.length) {
      firedFinalCutPost = true;
      if (activeCharInfo.value?.postProcessCutTransition !== false && usePostProcess) {
        postController.playStartIntro(activeCharInfo.value?.postProcessCutTransitionMs ?? 800);
      }
    }
    if (cutIdx !== -1) lastIntroCutIdx = cutIdx;
  }
  softMaskRenderer.bindActiveTarget(usePostProcess, canvasW, canvasH);
  gl.clearColor(0, 0, 0.067, 1);
  gl.clear(gl.COLOR_BUFFER_BIT);

  if (activeCharacter && activeCharacter.spineStudent) {
    activeCharacter.updateScheduledEffects(delta);

    const layers = activeCharacter.sortedLayers;
    for (let i = 0; i < layers.length; i++) {
      const layer = layers[i];
      if (!layer || !layer.visible) {
        if (layer === activeCharacter.spineStudent) {
          touchPhysics.clearAppliedTouchOffset();
        }
        continue;
      }
      const {
        skeleton,
        state,
        mvp,
        beforeUpdateWorldTransforms,
        isPma,
        stencilMask,
      } = layer;
      state.update(delta);
      if (typeof skeleton.update === "function") {
        skeleton.update(delta);
      }
      if (layer === activeCharacter.spineStudent) {
        touchPhysics.clearAppliedTouchOffset();
      }
      state.apply(skeleton);
      if (typeof beforeUpdateWorldTransforms === "function") {
        beforeUpdateWorldTransforms(delta);
      }
      updateWorldTransformSafe(skeleton, "update");

      const maskRes = stencilMask ? softMaskRenderer.ensureSoftMask(canvasW, canvasH) : null;
      const sm = maskRes ? maskRes.sm : null;
      if (maskRes?.changed) softMaskRenderer.bindActiveTarget(usePostProcess, canvasW, canvasH);
      if (!stencilMask || !sm) {
        shader.bind();
        shader.setUniformi(spine.Shader.SAMPLER, 0);
        shader.setUniform4x4f(spine.Shader.MVP_MATRIX, mvp.values);

        batcher.begin(shader);
        skeletonRenderer.premultipliedAlpha = Boolean(isPma);
        skeletonRenderer.draw(batcher, skeleton);
        batcher.end();
        shader.unbind();
      } else {
        const origDrawOrder = skeleton.drawOrder;
        const scratch = stencilMask.scratchOrder;
        softMaskRenderer.drawSlotRange(
          skeleton,
          mvp,
          isPma,
          origDrawOrder,
          scratch,
          0,
          stencilMask.bgLightStart - 1,
        );
        softMaskRenderer.drawMaskedRange(
          sm,
          usePostProcess,
          canvasW,
          canvasH,
          skeleton,
          mvp,
          isPma,
          origDrawOrder,
          scratch,
          stencilMask.bgMaskIdx,
          stencilMask.bgLightStart,
          stencilMask.bgLightEnd,
        );
        softMaskRenderer.drawMaskedRange(
          sm,
          usePostProcess,
          canvasW,
          canvasH,
          skeleton,
          mvp,
          isPma,
          origDrawOrder,
          scratch,
          stencilMask.chaMaskIdx,
          stencilMask.chaLightStart,
          stencilMask.chaLightEnd,
        );
        softMaskRenderer.drawSlotRange(
          skeleton,
          mvp,
          isPma,
          origDrawOrder,
          scratch,
          stencilMask.chaMaskIdx + 1,
          origDrawOrder.length - 1,
        );
      }
    }

    cameraMaskLag.update(delta, activeCharInfo.value);
  }

  const wantBokeh = Boolean(
    userConfig.bokehShow && userConfig.bokehOpacity > 0 && bokehLayerRef.value,
  );
  const wantGlitter = Boolean(
    userConfig.glitterShow && userConfig.glitterOpacity > 0 && glitterLayerRef.value,
  );
  if (wantBokeh || wantGlitter) {
    fxViewport.width = canvasW;
    fxViewport.height = canvasH;
    runSharedFxPasses(() => {
      if (wantBokeh) {
        bokehLayerRef.value.render?.(
          gl,
          fxViewport,
          now,
          delta,
          maskLagOffset,
          bokehElapsedTime.value,
        );
      }
      if (wantGlitter) {
        glitterLayerRef.value.render?.(
          gl,
          fxViewport,
          now,
          delta,
          maskLagOffset,
          bokehElapsedTime.value,
        );
      }
    });
  }

  if (usePostProcess) {
    postController.renderToScreen();
  }
};

const initWebGLPipeline = (canvas) => {
  renderScale = 1;
  canvas.width = Math.max(1, Math.round(windowOriginalWidth * renderScale));
  canvas.height = Math.max(1, Math.round(windowOriginalHeight * renderScale));

  const config = {
    alpha: false,
    depth: false,
    premultipliedAlpha: false,
    antialias: false,
    stencil: false,
    preserveDrawingBuffer: false,
    powerPreference: "low-power",
  };
  gl =
    canvas.getContext("webgl2", config) ||
    canvas.getContext("webgl", config) ||
    canvas.getContext("experimental-webgl", config);
  if (!gl) {
    throw new Error("WebGL is unavailable.");
  }

  shader = spine.Shader.newTwoColoredTextured(gl);
  batcher = new spine.PolygonBatcher(gl);
  skeletonRenderer = new spine.SkeletonRenderer(gl);
  gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false);
  if (spine.GLTexture) spine.GLTexture.DISABLE_UNPACK_PREMULTIPLIED_ALPHA_WEBGL = true;
  assetManager = new spine.AssetManager(gl);

  gl.viewport(0, 0, canvas.width, canvas.height);
  gl.clearColor(0, 0, 0.067, 1);
  gl.clear(gl.COLOR_BUFFER_BIT);
};

const handleContextLost = (e) => {
  e.preventDefault();
  if (isContextLost) return;
  isContextLost = true;
  characterLoadToken += 1;
  lastFrameTime = 0;
  lastRenderTime = 0;
  stopRenderLoop();
  syncPauseState();
  touchPhysics.resetTouchState();
  if (activeCharacter) {
    activeCharacter.destroy();
    activeCharacter = null;
    window.activeCharacter = null;
    clearDevCharacterRefs();
  }
  bokehLayerRef.value?.disposeGl?.();
  glitterLayerRef.value?.disposeGl?.();
  softMaskRenderer.disposeSoftMask();
  if (postController) {
    postController.destroy();
    postController = null;
  }
  shader = null;
  batcher = null;
  skeletonRenderer = null;
  assetManager = null;
};

const handleContextRestored = async () => {
  if (isUnmounted) return;
  const canvas = canvasRef.value;
  if (!canvas) return;
  initWebGLPipeline(canvas);
  isContextLost = false;
  lastFrameTime = 0;
  lastRenderTime = 0;
  syncPauseState();
  startRenderLoop();
  if (playRule && infoMap && props.currentPlay) {
    await loadActiveCharacter(props.currentPlay);
  }
};

const initWebGL = () => {
  const canvas = canvasRef.value;
  if (!canvas) {
    throw new Error("Canvas element not found.");
  }

  canvas.addEventListener("webglcontextlost", handleContextLost);
  canvas.addEventListener("webglcontextrestored", handleContextRestored);
  initWebGLPipeline(canvas);

  touchPhysics.attachListeners();

  lastFrameTime = 0;
  lastRenderTime = 0;
  startRenderLoop();
};

const { attachWallpaperBridge, detachWallpaperBridge } = useWallpaperBridge({
  userConfig,
  DEFAULT_USER_CONFIG,
  defaultSubtitlePos,
  getActiveCharacter: () => activeCharacter,
  ensureBaClickFx,
  syncPostProcessToggles,
  applyEditModeState,
  setWpPaused: (v) => {
    isWpPaused = v;
  },
  syncPauseState,
  setTargetFps: (fps) => {
    targetFps = fps;
    lastRenderTime = 0;
    setBaClickFxTargetFps(fps);
  },
  triggerBubblePreview,
  clearBubblePreview,
  onTransformChanged: () => {
    characterAnchorRev.value += 1;
  },
});
attachWallpaperBridge();

const handleResize = () => {
  windowOriginalWidth = Math.max(1, window.innerWidth);
  windowOriginalHeight = Math.max(1, window.innerHeight);
  viewportSizeRef.width = windowOriginalWidth;
  viewportSizeRef.height = windowOriginalHeight;
  viewportRefScale.value = computeRefScale(windowOriginalWidth, windowOriginalHeight);
  renderScale = 1;
  const w = Math.max(1, Math.round(windowOriginalWidth * renderScale));
  const h = Math.max(1, Math.round(windowOriginalHeight * renderScale));
  const canvas = canvasRef.value;
  if (canvas) {
    canvas.width = w;
    canvas.height = h;
  }
  if (gl && !gl.isContextLost?.()) {
    gl.viewport(0, 0, w, h);
  }
  postController?.resize?.(w, h);
  activeCharacter?.updateTransformAndBounds();
  characterAnchorRev.value += 1;
};

const handleVisibilityChange = () => {
  isTabHidden = document.hidden;
  syncPauseState();
};

watch(
  () => props.currentPlay,
  async (newPlay) => {
    if (!playRule || !infoMap) return;
    await loadActiveCharacter(newPlay);
  },
);

let isUnmounted = false;
const devJsonUnsubs = [];

onMounted(async () => {
  attachBaClickFxListeners();
  initWebGL();
  window.addEventListener("resize", handleResize);
  document.addEventListener("visibilitychange", handleVisibilityChange);
  attachDevListeners();
  if (IS_DEV) {
    devJsonUnsubs.push(
      onDevJsonUpdate("playRule.json", (data) => {
        if (!data || typeof data !== "object") return;
        playRule = data;
        devControls?.devApplyPlayRule?.(data);
      }),
      onDevJsonUpdate("subtitles.json", (data) => {
        const nextSubs = data || {};
        setSubtitleList(nextSubs);
        const sidKey = String(activeCharSid.value ?? "default");
        devSubtitlesRef.value = Array.isArray(nextSubs)
          ? nextSubs
          : nextSubs?.[sidKey] || nextSubs?.default || [];
      }),
      onDevJsonUpdate("info.json", async (data) => {
        if (!data || typeof data !== "object") return;
        const prevInfo = getCharacterInfo(activeCharSid.value);
        infoMap = data;
        const nextInfo = getCharacterInfo(activeCharSid.value);
        activeCharInfo.value = nextInfo;
        const coreKeys = ["resourceId", "skel", "atlas", "postProcessFiles", "bgm", "extraScenes"];
        const coreChanged = coreKeys.some(
          (k) => JSON.stringify(prevInfo?.[k] ?? null) !== JSON.stringify(nextInfo?.[k] ?? null),
        );
        if (coreChanged && props.currentPlay) {
          await loadActiveCharacter(props.currentPlay);
          return;
        }
        if (activeCharacter) {
          const skeleton = activeCharacter.spineStudent?.skeleton;
          if (skeleton && nextInfo?.bones && typeof nextInfo.bones === "object") {
            const prevMap = activeCharacter.touchBoneMap || {};
            const actionPriority = ["pat1", "pat2", "cheek", "talk", "look"];
            const boneCfg = nextInfo.bones;
            const orderedKeys = [
              ...actionPriority.filter((k) => boneCfg[k]),
              ...Object.keys(boneCfg).filter(
                (k) => k !== "camera" && k !== "pan" && !actionPriority.includes(k),
              ),
            ];
            const nextMap = {};
            for (const actionKey of orderedKeys) {
              const cfg = boneCfg[actionKey];
              const hitboxName = typeof cfg === "object" ? cfg?.hitbox : cfg;
              const controlName =
                typeof cfg === "object" ? cfg?.control || cfg?.hitbox : cfg;
              const hitboxBone = hitboxName
                ? findBoneCaseInsensitive(skeleton, hitboxName)
                : null;
              if (!hitboxBone) continue;
              const controlBone =
                (controlName ? findBoneCaseInsensitive(skeleton, controlName) : null) ||
                hitboxBone;
              const prevEntry = prevMap[actionKey];
              const sameBone = prevEntry?.bone === hitboxBone;
              nextMap[actionKey] = {
                bone: hitboxBone,
                controlBone,
                initialWorldX: sameBone ? prevEntry.initialWorldX : hitboxBone.worldX,
                initialWorldY: sameBone ? prevEntry.initialWorldY : hitboxBone.worldY,
                initialWorldScale: sameBone
                  ? prevEntry.initialWorldScale
                  : Math.hypot(hitboxBone.a, hitboxBone.c) || 1,
                point: sameBone && prevEntry.point ? { ...prevEntry.point } : { x: 0, y: 0 },
              };
            }
            activeCharacter.touchBoneMap = nextMap;
            touchPhysics.resetTouchState();
          }
          activeCharacter.applySlotOverrides?.(nextInfo.slotOverrides || {});
          activeCharacter.updateTransformAndBounds({ preserveSubtitle: true });
          cameraMaskLag.reset();
          syncEditBoxes();
        }
      }),
      onDevJsonUpdate("bokeh.json", (data) => {
        bokehConfigMap = data || {};
        syncActiveEffectConfigs(activeCharSid.value);
      }),
      onDevJsonUpdate("glitter.json", (data) => {
        glitterConfigMap = data || {};
        syncActiveEffectConfigs(activeCharSid.value);
      }),
    );
  }
  await fetchData();
  if (isUnmounted) return;

  if (props.currentPlay) {
    await loadActiveCharacter(props.currentPlay);
    if (isUnmounted) return;
  }
  initBaClickFx();
});

onUnmounted(() => {
  isUnmounted = true;
  characterLoadToken += 1;
  detachWallpaperBridge();
  window.removeEventListener("resize", handleResize);
  document.removeEventListener("visibilitychange", handleVisibilityChange);
  disposeDevTools();
  while (devJsonUnsubs.length) devJsonUnsubs.pop()();
  disposeBaClickFx();
  disposeHitboxEditor();
  touchPhysics.detachListeners();

  stopRenderLoop();

  if (canvasRef.value) {
    canvasRef.value.removeEventListener("webglcontextlost", handleContextLost);
    canvasRef.value.removeEventListener("webglcontextrestored", handleContextRestored);
  }
  disposeSubtitles();
  if (activeCharacter) {
    activeCharacter.destroy();
    activeCharacter = null;
    window.activeCharacter = null;
    clearDevCharacterRefs();
  }
  const canDeleteGl = Boolean(gl && !gl.isContextLost?.());
  if (assetManager) {
    if (canDeleteGl) assetManager.removeAll();
    assetManager = null;
  }
  if (shader) {
    if (canDeleteGl) shader.dispose?.();
    shader = null;
  }
  softMaskRenderer.disposeSoftMask();
  if (batcher) {
    if (canDeleteGl) batcher.dispose?.();
    batcher = null;
  }
  skeletonRenderer = null;
  bokehLayerRef.value?.disposeGl?.();
  glitterLayerRef.value?.disposeGl?.();
  if (postController) {
    postController.destroy();
    postController = null;
  }
  if (gl) {
    if (canDeleteGl) gl.getExtension("WEBGL_lose_context")?.loseContext();
    gl = null;
  }
});
</script>

<template>
  <div class="stage-viewport" :class="{ 'is-dev-shrunk': hasDevInsets }">
    <div class="stage-box" :style="devStageStyle">
      <canvas
        ref="canvasRef"
        class="main-container"
        :style="
          bokehDebugScale !== 1
            ? {
                transform: `scale(${bokehDebugScale})`,
                transformOrigin: 'center center',
              }
            : undefined
        "
      ></canvas>
      <div
        ref="baFxCanvasRef"
        class="ba-click-fx-canvas"
        aria-hidden="true"
      ></div>

      <!-- Layer Bokeh Mandiri + Kuas Spawn Mask & Seed Debugger (Tekan B saat dev) -->
      <BokehLayer
        ref="bokehLayerRef"
        :character-sid="activeCharSid"
        :character-info="activeCharInfo"
        :effect-config="activeBokehConfig"
        :user-config="userConfig"
        :fade-out-amount="effectFadeAmount"
        :mask-offset="maskLagOffset"
        :paused="isPaused"
        :debug-mode="IS_DEV ? activeFxDebug === 'bokeh' : false"
        :embedded-target="IS_DEV ? '#dbp-bokeh-mount' : ''"
        @update:debug-scale="bokehDebugScale = $event"
      />

      <GlitterLayer
        ref="glitterLayerRef"
        :character-sid="activeCharSid"
        :character-info="activeCharInfo"
        :effect-config="activeGlitterConfig"
        :user-config="userConfig"
        :fade-out-amount="effectFadeAmount"
        :mask-offset="maskLagOffset"
        :paused="isPaused"
        :debug-mode="IS_DEV ? activeFxDebug === 'glitter' : false"
        :embedded-target="IS_DEV ? '#dbp-glitter-mount' : ''"
        :style="
          bokehDebugScale !== 1
            ? {
                transform: `scale(${bokehDebugScale})`,
                transformOrigin: 'center center',
              }
            : undefined
        "
      />

      <div class="main-container main-container-effect" ref="effectArea" :style="devOverlayScaleStyle"></div>

      <div v-if="userConfig.editMode" class="edit-overlay">
        <div class="edit-toolbar">
          <button class="edit-btn" @click="copyBoundsConfig">Copy info.json</button>
          <button v-if="IS_DEV" class="edit-btn" @click="saveBoundsConfig">Save Bounds</button>
          <button class="edit-btn edit-btn-danger" @click="resetCharacterLayout">
            Reset
          </button>
          <span v-if="editStatusText" class="edit-status">{{
            editStatusText
          }}</span>
        </div>

        <div class="edit-boxes-layer" :style="devOverlayScaleStyle">
          <div
            v-for="box in editBoxes"
            :key="box.key"
            class="edit-hitbox"
            :style="{
              left: `${box.left}px`,
              top: `${box.top}px`,
              width: `${box.width}px`,
              height: `${box.height}px`,
              backgroundColor: box.color,
              transform: `rotate(${box.angle}rad)`,
            }"
            @pointerdown="onEditPointerDown($event, 'hitbox', box.key, 'move')"
            @wheel="onEditHitboxWheel($event, box.key)"
          >
            <div
              class="edit-rotate-handle"
              @pointerdown="onEditPointerDown($event, 'hitbox', box.key, 'rotate')"
            ></div>
            <span class="edit-hitbox-label">{{ box.label }}</span>
            <div
              class="edit-resize-handle"
              @pointerdown="onEditPointerDown($event, 'hitbox', box.key, 'resize')"
            ></div>
          </div>
        </div>
      </div>

      <div class="subtitle-scale-layer" :style="devOverlayScaleStyle">
        <transition name="ba-bubble-fade">
          <div
            v-if="
              userConfig.subtitleDisplayMode === 'bubble' &&
              userConfig.subtitleShow &&
              !userConfig.editMode &&
              Boolean(bubbleDisplayText)
            "
            class="ba-comic-bubble"
            :data-tail="bubbleLayout.tail"
            :style="bubbleLayout.style"
          >
            <span class="ba-comic-bubble-text">{{ bubbleDisplayText }}</span>
          </div>
        </transition>

        <transition name="vn-sub-fade">
          <div
            v-if="
              (userConfig.subtitleDisplayMode !== 'bubble' &&
                userConfig.subtitleShow &&
                displayedSubtitleLines.length > 0) ||
              userConfig.editMode
            "
            class="vn-subtitle-wrapper"
            :class="{ 'is-editing': userConfig.editMode }"
            :style="subtitleWrapperStyle"
            @pointerdown="onEditPointerDown($event, 'subtitle', null, 'move')"
          >
            <div
              v-for="(line, index) in displayedSubtitleLines"
              :key="index"
              class="vn-subtitle-line"
              :style="subtitleTextStyle"
            >
              <span class="subtitle-dash">—</span>
              <span class="subtitle-text">{{ line }}</span>
            </div>
          </div>
        </transition>
      </div>

      <div
        v-if="userConfig.showFps || IS_DEV"
        ref="fpsHudRef"
        class="fps-hud"
        aria-hidden="true"
      >
        -- FPS
      </div>
    </div>
  </div>

  <component :is="DevHitboxToggle" v-if="IS_DEV && DevHitboxToggle" :style="devHitboxPillStyle" />

  <DevBonePicker
    v-if="IS_DEV && DevBonePicker"
    :spine="devSpineRef"
    :canvas="canvasRef"
    :char-sid="activeCharSid"
    :char-info="activeCharInfo"
    :play-rule="devPlayRuleRef"
    :subtitles="devSubtitlesRef"
    :dev-controls="devControls"
    @update:slot-overrides="onDevSlotOverridesUpdate"
    @update:viewport-insets="onDevViewportInsets"
    @update:active-fx-debug="activeFxDebug = $event"
  />
</template>

<style scoped>
.stage-viewport {
  position: fixed;
  inset: 0;
  background: #0b0f17;
  overflow: hidden;
}

.stage-box {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  overflow: hidden;
}

.main-container {
  display: block;
  width: 100%;
  height: 100%;
  overflow: hidden;
  z-index: -1;
}

.ba-click-fx-canvas {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  z-index: 8;
  pointer-events: none;
  overflow: hidden;
}

.main-container.main-container-effect {
  z-index: 4;
  background-color: #000000;
  opacity: 0;
  position: absolute;
  top: 0;
  left: 0;
  pointer-events: none;
}

.edit-overlay {
  position: absolute;
  inset: 0;
  z-index: 6;
  pointer-events: none;
}

.edit-boxes-layer {
  position: absolute;
  inset: 0;
  pointer-events: none;
}

.subtitle-scale-layer {
  position: absolute;
  inset: 0;
  pointer-events: none;
  z-index: 7;
}

.edit-toolbar {
  position: fixed;
  top: 16px;
  right: 16px;
  z-index: 10;
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 8px 12px;
  border-radius: 8px;
  background: rgba(15, 20, 28, 0.85);
  border: 1px solid rgba(255, 255, 255, 0.2);
  color: #f4f6f8;
  font-family: "Noto Sans";
  font-size: 12px;
  pointer-events: auto;
  backdrop-filter: blur(6px);
}

.edit-btn {
  padding: 4px 10px;
  border: 1px solid rgba(255, 255, 255, 0.25);
  border-radius: 5px;
  background: rgba(255, 255, 255, 0.1);
  color: #fff;
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
}

.edit-btn:hover {
  background: rgba(255, 255, 255, 0.22);
}

.edit-btn-danger {
  border-color: rgba(248, 113, 113, 0.5);
  background: rgba(239, 68, 68, 0.25);
}

.edit-btn-danger:hover {
  background: rgba(239, 68, 68, 0.45);
}

.edit-status {
  color: #4ade80;
  font-weight: 600;
}

.edit-hitbox {
  position: absolute;
  box-sizing: border-box;
  border: 2px dashed #ffffff;
  display: flex;
  align-items: center;
  justify-content: center;
  cursor: move;
  pointer-events: auto;
  user-select: none;
}

.edit-hitbox-label {
  color: #ffffff;
  font-family: "Noto Sans";
  font-size: 12px;
  font-weight: 700;
  text-shadow: 0 1px 3px rgba(0, 0, 0, 0.9);
  pointer-events: none;
}

.edit-rotate-handle {
  position: absolute;
  top: -22px;
  left: 50%;
  transform: translateX(-50%);
  width: 12px;
  height: 12px;
  border-radius: 50%;
  background: #38bdf8;
  border: 2px solid #0f172a;
  cursor: grab;
  pointer-events: auto;
}

.edit-rotate-handle::after {
  content: "";
  position: absolute;
  top: 10px;
  left: 50%;
  transform: translateX(-50%);
  width: 2px;
  height: 10px;
  background: #ffffff;
}

.edit-resize-handle {
  position: absolute;
  right: -6px;
  bottom: -6px;
  width: 12px;
  height: 12px;
  border-radius: 50%;
  background: #ffffff;
  border: 2px solid #0f172a;
  cursor: nwse-resize;
  pointer-events: auto;
}

.vn-subtitle-wrapper {
  position: absolute;
  z-index: 7;
  display: flex;
  flex-direction: column;
  justify-content: flex-start;
  box-sizing: border-box;
  min-width: 280px;
  padding: 8px 12px;
  pointer-events: none;
}

.vn-subtitle-wrapper.is-editing {
  border: 2px dashed #38bdf8;
  border-radius: 6px;
  cursor: move;
  pointer-events: auto;
  user-select: none;
}

.vn-subtitle-line {
  display: flex;
  align-items: flex-start;
  gap: 0.35em;
  font-family: "Noto Sans";
  font-weight: 500;
  line-height: 1.42;
  text-align: left;
  color: #ffffff;
  text-shadow:
    0 1px 3px rgba(0, 0, 0, 0.92),
    0 0 8px rgba(0, 0, 0, 0.65);
}

.subtitle-dash {
  flex-shrink: 0;
}

.subtitle-text {
  white-space: pre-line;
}

.vn-subtitle-line + .vn-subtitle-line {
  margin-top: 4px;
}

.vn-sub-fade-enter-active,
.vn-sub-fade-leave-active {
  transition: opacity 0.25s ease;
}

.vn-sub-fade-enter-from,
.vn-sub-fade-leave-to {
  opacity: 0;
}

.ba-comic-bubble {
  position: absolute;
  z-index: 7;
  box-sizing: border-box;
  pointer-events: none;
  user-select: none;
  background: #ffffff;
  opacity: 0.92;
  border: none;
  border-radius: 999px;
  padding: calc(11px * var(--bubble-sc, 1)) calc(24px * var(--bubble-sc, 1));
  min-width: calc(72px * var(--bubble-sc, 1));
  max-width: calc(260px * var(--bubble-sc, 1));
  text-align: center;
  filter: drop-shadow(0 calc(6px * var(--bubble-sc, 1)) calc(18px * var(--bubble-sc, 1)) rgba(15, 23, 42, 0.14));
}

.ba-comic-bubble-text {
  display: inline-block;
  font-family: "Segoe UI", "Malgun Gothic", "Noto Sans", sans-serif;
  font-size: calc(15.5px * var(--bubble-sc, 1));
  line-height: 1.35;
  font-weight: 400;
  letter-spacing: -0.01em;
  color: #3a3f47;
  white-space: pre-line;
  word-break: break-word;
}

.ba-comic-bubble[data-tail="left"]::after {
  content: "";
  position: absolute;
  right: calc(100% - 4px * var(--bubble-sc, 1));
  top: 50%;
  transform: translateY(-50%);
  width: 0;
  height: 0;
  border-top: calc(7px * var(--bubble-sc, 1)) solid transparent;
  border-bottom: calc(7px * var(--bubble-sc, 1)) solid transparent;
  border-right: calc(13px * var(--bubble-sc, 1)) solid #ffffff;
}

.ba-comic-bubble[data-tail="right"]::after {
  content: "";
  position: absolute;
  left: calc(100% - 4px * var(--bubble-sc, 1));
  top: 50%;
  transform: translateY(-50%);
  width: 0;
  height: 0;
  border-top: calc(7px * var(--bubble-sc, 1)) solid transparent;
  border-bottom: calc(7px * var(--bubble-sc, 1)) solid transparent;
  border-left: calc(13px * var(--bubble-sc, 1)) solid #ffffff;
}

.ba-bubble-fade-enter-active {
  transition: opacity 0.24s ease-out;
}

.ba-bubble-fade-leave-active {
  transition: opacity 0.22s ease-in;
}

.ba-bubble-fade-enter-from,
.ba-bubble-fade-leave-to {
  opacity: 0;
}

.dev-hitbox-pill {
  position: fixed;
  bottom: 8px;
  left: 8px;
  z-index: 9999;
  background: rgba(15, 20, 29, 0.92);
  border: 1px solid #384357;
  color: #e2e8f0;
  font: 11px/1.2 ui-monospace, SFMono-Regular, Menlo, monospace;
  padding: 4px 8px;
  border-radius: 4px;
  cursor: pointer;
}

.dev-hitbox-pill:hover {
  background: #2d3748;
}

.dev-hitbox-pill.is-active {
  background: #2563eb;
  border-color: #3b82f6;
  color: #fff;
}

.fps-hud {
  position: absolute;
  top: 10px;
  right: 10px;
  z-index: 9999;
  padding: 4px 8px;
  border-radius: 4px;
  background: rgba(11, 15, 23, 0.78);
  border: 1px solid rgba(148, 163, 184, 0.28);
  color: #e2e8f0;
  font: 600 11px/1.2 ui-monospace, SFMono-Regular, Menlo, monospace;
  letter-spacing: 0.02em;
  pointer-events: none;
  user-select: none;
  white-space: nowrap;
}
</style>
