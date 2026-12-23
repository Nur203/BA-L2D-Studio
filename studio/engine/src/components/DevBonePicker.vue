<script setup>
import { ref, reactive, computed, watch, onMounted, onUnmounted, nextTick } from "vue";
import { matchSlotPattern } from "../js/spineUtils.js";
import { saveDevFile } from "../composables/useDevTools.js";

const IS_DEV = import.meta.env.DEV;

const props = defineProps({
  spine: { type: Object, default: null },
  canvas: { type: Object, default: null },
  charSid: { type: String, default: "default" },
  charInfo: { type: Object, default: () => ({}) },
  playRule: { type: Object, default: () => ({}) },
  subtitles: { type: Array, default: () => [] },
  devControls: { type: Object, default: null },
  hybridMode: { type: Boolean, default: false },
  topOffset: { type: Number, default: 0 },
  externalSelectedBone: { type: String, default: "" },
});

const emit = defineEmits([
  "update:slot-overrides",
  "update:viewport-insets",
  "update:active-fx-debug",
  "update:active-tab",
  "request-close",
]);

const ROLES = ["none", "camera", "pan", "eyeTrack", "talk", "headpat", "headpat2", "cheek"];
const HEURISTIC_RE = /eye|head|touch|pat|look|hair|phys/i;

const overlayRef = ref(null);
const listRef = ref(null);
const isOpen = ref(Boolean(props.hybridMode));
const pickMode = ref(false);
const activeTab = ref("bones");
const searchQuery = ref("");
const hoveredBoneName = ref("");
const selectedBoneName = ref("");
const hoveredSlotName = ref("");
const canvasZoom = ref(1);
const PP_ITEMS = [
  { key: "chromaticAberration", label: "Chromatic Aberration" },
  { key: "colorAdjustments", label: "Color Adjustments" },
  { key: "depthOfField", label: "Depth of Field" },
  { key: "liftGammaGain", label: "Lift / Gamma / Gain" },
  { key: "paniniProjection", label: "Panini Projection" },
];
const ppState = reactive({
  enabled: true,
  chromaticAberration: true,
  colorAdjustments: true,
  depthOfField: true,
  liftGammaGain: true,
  paniniProjection: false,
  linearColorSpace: true,
  hdrBuffer: true,
  hdrActive: false,
});
const ppParams = reactive({
  postExposure: 0,
  contrast: 0,
  saturation: 0,
  colorFilter: { r: 1, g: 1, b: 1 },
  lift: { x: 1, y: 1, z: 1, w: 0 },
  gamma: { x: 1, y: 1, z: 1, w: 0 },
  gain: { x: 1, y: 1, z: 1, w: 0 },
  caIntensity: 0,
  dofRadius: 0,
  paniniDistance: 0,
  paniniCrop: 0,
});
const ppLoaded = ref(false);
const syncPpParamsFromHost = () => {
  const next = props.devControls?.getPostProcessParams?.();
  if (next && typeof next === "object") {
    ppParams.postExposure = Number(next.postExposure ?? 0);
    ppParams.contrast = Number(next.contrast ?? 0);
    ppParams.saturation = Number(next.saturation ?? 0);
    ppParams.caIntensity = Number(next.caIntensity ?? 0);
    ppParams.dofRadius = Number(next.dofRadius ?? 0);
    ppParams.paniniDistance = Number(next.paniniDistance ?? 0);
    ppParams.paniniCrop = Number(next.paniniCrop ?? 0);
    if (next.colorFilter) Object.assign(ppParams.colorFilter, next.colorFilter);
    if (next.lift) Object.assign(ppParams.lift, next.lift);
    if (next.gamma) Object.assign(ppParams.gamma, next.gamma);
    if (next.gain) Object.assign(ppParams.gain, next.gain);
    ppLoaded.value = true;
  } else {
    ppLoaded.value = false;
  }
};
const syncPpStateFromHost = () => {
  const next = props.devControls?.getPostProcessState?.();
  if (next && typeof next === "object") Object.assign(ppState, next);
  syncPpParamsFromHost();
};
const updatePpKey = (key, value) => {
  ppState[key] = Boolean(value);
  const res = props.devControls?.setPostProcessState?.({ [key]: ppState[key] });
  if (res && typeof res === "object") Object.assign(ppState, res);
};
const updatePpNum = (key, raw) => {
  if (raw === "" || raw === null || raw === undefined) return;
  const val = Number(raw);
  if (!Number.isFinite(val)) return;
  ppParams[key] = val;
  props.devControls?.setPostProcessParams?.({ [key]: val });
};
const updatePpVec = (group, ch, raw) => {
  if (raw === "" || raw === null || raw === undefined) return;
  const val = Number(raw);
  if (!Number.isFinite(val)) return;
  ppParams[group][ch] = val;
  props.devControls?.setPostProcessParams?.({ [group]: { [ch]: val } });
};
const setAllPpEffects = (on) => {
  const patch = {};
  for (const item of PP_ITEMS) patch[item.key] = Boolean(on);
  if (on) patch.enabled = true;
  Object.assign(ppState, patch);
  const res = props.devControls?.setPostProcessState?.(patch);
  if (res && typeof res === "object") Object.assign(ppState, res);
};
const resetPpEffects = () => {
  const patch = {
    enabled: true,
    chromaticAberration: true,
    colorAdjustments: true,
    depthOfField: true,
    liftGammaGain: true,
    paniniProjection: false,
    linearColorSpace: true,
    hdrBuffer: true,
  };
  Object.assign(ppState, patch);
  const res = props.devControls?.setPostProcessState?.(patch);
  if (res && typeof res === "object") Object.assign(ppState, res);
};
const resetPpParams = () => {
  const next = props.devControls?.resetPostProcessParams?.();
  if (next) syncPpParamsFromHost();
  copyStatus.value = "PP values reset";
  clearTimeout(statusTimer);
  statusTimer = setTimeout(() => (copyStatus.value = ""), 1800);
};
const savePpJsonFiles = async () => {
  const files = props.devControls?.getPostProcessJsonFiles?.() || {};
  const entries = Object.entries(files);
  if (entries.length === 0) {
    copyStatus.value = "No PP JSON loaded";
    return;
  }
  let okCount = 0;
  for (const [relPath, content] of entries) {
    const res = await saveDevFile(relPath, { content });
    if (res?.ok) okCount += 1;
    else {
      copyStatus.value = `Err: ${res?.error || relPath}`;
      return;
    }
  }
  copyStatus.value = `Saved ${okCount} effects JSON`;
  clearTimeout(statusTimer);
  statusTimer = setTimeout(() => (copyStatus.value = ""), 2200);
};
watch(() => props.devControls, syncPpStateFromHost, { immediate: true });
watch(activeTab, (tab) => {
  if (tab === "postprocess") syncPpStateFromHost();
  if (tab === "preview") setPureModeState(true);
});
const slotVertsScratch = [];
const copyStatus = ref("");
const boneNames = ref([]);
const boneParentMap = ref({});
const boneChildrenMap = ref({});
const collapsedBones = reactive(new Set());
let lastBonesSkeletonData = null;
const talkAnims = ref([]);
const hasPat2 = ref(false);
const hasPinch = ref(false);
const roleMap = reactive({});
const slotItems = ref([]);
const slotSearch = ref("");
const slotFilter = ref("all");
const slotOverrides = reactive({});
const previewAlphas = reactive({});
const newPattern = ref("");
const selectedSlots = ref(new Set());
const batchAlpha = ref(1);
let lastSelectedIdx = -1;
let controlMap = {};
let rafId = null;
let statusTimer = null;

const SINGLETON_ROLES = new Set(["camera", "pan", "eyeTrack", "talk", "headpat", "headpat2", "cheek"]);

const setBoneRole = (boneName, role, syncNative = true) => {
  if (!boneName) return;
  if (SINGLETON_ROLES.has(role)) {
    for (const k of Object.keys(roleMap)) {
      if (k !== boneName && roleMap[k] === role) roleMap[k] = "none";
    }
  }
  roleMap[boneName] = role;
  if (syncNative) {
    props.devControls?.devSetBoneRole?.(boneName, role);
  }
};

const seedExistingRole = (key, entry, targetMap, nextControlMap) => {
  const hitbox = typeof entry === "object" && entry !== null ? entry.hitbox : entry;
  if (!hitbox || typeof hitbox !== "string") return;
  if (typeof entry === "object" && entry?.control) {
    nextControlMap[hitbox] = entry.control;
  }
  if (/^look/i.test(key)) targetMap[hitbox] = "eyeTrack";
  else if (/^pat2$/i.test(key)) targetMap[hitbox] = "headpat2";
  else if (/^pat/i.test(key)) targetMap[hitbox] = "headpat";
  else if (/^(cheek|chin)$/i.test(key)) targetMap[hitbox] = "cheek";
  else targetMap[hitbox] = "talk";
};

const findPriorityBone = (rawBones, regexList, excludeName = null) => {
  for (const re of regexList) {
    const match = rawBones.find((b) => b?.name && b.name !== excludeName && re.test(b.name));
    if (match) return match.name;
  }
  return null;
};

const autoMapRoles = (overwrite = false) => {
  if (!IS_DEV) return;
  const rawBones = props.spine?.skeleton?.data?.bones || [];
  const rawAnims = props.spine?.skeleton?.data?.animations || [];

  const talkSet = new Set();
  for (const a of rawAnims) {
    if (a?.name && /^Talk_\d+(_[MA])?$/i.test(a.name)) {
      talkSet.add(a.name.replace(/_[MA]$/i, ""));
    }
  }
  talkAnims.value = [...talkSet].sort(
    (a, b) => Number(a.match(/\d+/)?.[0] || 0) - Number(b.match(/\d+/)?.[0] || 0),
  );

  const assignRole = (role, regexList, excludeName = null) => {
    const target = findPriorityBone(rawBones, regexList, excludeName);
    if (!target) return null;
    const existingKey = Object.keys(roleMap).find((k) => roleMap[k] === role) || null;
    if (!overwrite && existingKey) return existingKey;
    setBoneRole(target, role, false);
    return target;
  };

  assignRole("eyeTrack", [/^touch_eye_key$/i, /^touch_eye$/i, /eye.*target|look/i, /^head$/i]);
  const patBone = assignRole("headpat", [/^touch_point(_?0?1)?$/i, /pat(_?0?1)?/i, /^head$/i]);

  hasPat2.value = rawAnims.some((a) => a?.name && /^Pat2(_\d+)?(_[MA])?$/i.test(a.name));
  if (hasPat2.value) {
    assignRole("headpat2", [/^touch_point_?0?2$/i, /pat.*2|touch.*2/i, /^touch_point$/i], patBone);
  } else if (overwrite) {
    for (const k of Object.keys(roleMap)) {
      if (roleMap[k] === "headpat2") roleMap[k] = "none";
    }
  }

  hasPinch.value = rawAnims.some(
    (a) => a?.name && /(?:pinch|^Touch(?:End)?_\d+(?:_[AM])?$)/i.test(a.name),
  );
  if (hasPinch.value) {
    assignRole("cheek", [/^touch_cheek$/i, /cheek|pinch/i]);
  } else if (overwrite) {
    for (const k of Object.keys(roleMap)) {
      if (roleMap[k] === "cheek") roleMap[k] = "none";
    }
  }
  if (overwrite) {
    props.devControls?.devAutoMapBones?.(true);
  }
};

const getOverrideAlpha = (raw) => {
  if (typeof raw === "number") return raw;
  if (raw && typeof raw === "object") {
    if (raw.visible === false) return 0;
    if (typeof raw.forceAlpha === "number") return raw.forceAlpha;
    if (typeof raw.alphaMult === "number") return raw.alphaMult;
    if (typeof raw.alpha === "number") return raw.alpha;
  }
  return 1;
};

const getSlotEffectiveAlpha = (slotName) => {
  let val = 1;
  for (const [pat, raw] of Object.entries(slotOverrides)) {
    if (pat.includes("*") && matchSlotPattern(slotName, pat)) {
      val = getOverrideAlpha(raw);
    }
  }
  if (slotName in slotOverrides) {
    val = getOverrideAlpha(slotOverrides[slotName]);
  }
  if (slotName in previewAlphas) {
    val = previewAlphas[slotName];
  }
  return val;
};

const isSlotOverridden = (slotName) =>
  slotName in slotOverrides ||
  Object.keys(slotOverrides).some((p) => p.includes("*") && matchSlotPattern(slotName, p));

const emitSlotOverrides = () => {
  emit("update:slot-overrides", { ...slotOverrides, ...previewAlphas });
};

const setSlotAlpha = (key, val) => {
  const num = Number(Number(val).toFixed(2));
  if (key.includes("*") || key in slotOverrides) {
    slotOverrides[key] = num;
    delete previewAlphas[key];
  } else {
    previewAlphas[key] = num;
  }
  emitSlotOverrides();
};

const resetSlot = (key) => {
  delete previewAlphas[key];
  delete slotOverrides[key];
  emitSlotOverrides();
};

const toggleCommitOverride = (slotName) => {
  if (slotName in slotOverrides) {
    delete slotOverrides[slotName];
  } else {
    slotOverrides[slotName] = Number(getSlotEffectiveAlpha(slotName).toFixed(2));
    delete previewAlphas[slotName];
  }
  emitSlotOverrides();
};

const addPattern = () => {
  const pat = newPattern.value.trim();
  if (!pat) return;
  if (!(pat in slotOverrides)) slotOverrides[pat] = 1;
  newPattern.value = "";
  emitSlotOverrides();
};

const toggleSlotSelect = (slotName, idx, e) => {
  const next = new Set(selectedSlots.value);
  if (e?.shiftKey && lastSelectedIdx >= 0 && lastSelectedIdx < filteredSlots.value.length) {
    const start = Math.min(lastSelectedIdx, idx);
    const end = Math.max(lastSelectedIdx, idx);
    for (let i = start; i <= end; i++) {
      next.add(filteredSlots.value[i].name);
    }
  } else if (next.has(slotName)) {
    next.delete(slotName);
  } else {
    next.add(slotName);
  }
  lastSelectedIdx = idx;
  selectedSlots.value = next;
  if (next.size === 1) {
    batchAlpha.value = getSlotEffectiveAlpha([...next][0]);
  }
};

const selectVisibleSlots = () => {
  const next = new Set(selectedSlots.value);
  for (const s of filteredSlots.value) next.add(s.name);
  selectedSlots.value = next;
};

const clearSelectedSlots = () => {
  selectedSlots.value = new Set();
  lastSelectedIdx = -1;
};

const applyBatchAlpha = (val) => {
  const num = Number(Number(val).toFixed(2));
  batchAlpha.value = num;
  for (const name of selectedSlots.value) {
    if (name in slotOverrides) {
      slotOverrides[name] = num;
      delete previewAlphas[name];
    } else {
      previewAlphas[name] = num;
    }
  }
  emitSlotOverrides();
};

const resetBatchSlots = () => {
  for (const name of selectedSlots.value) {
    delete previewAlphas[name];
    delete slotOverrides[name];
  }
  batchAlpha.value = 1;
  emitSlotOverrides();
};

const commitBatchOverrides = () => {
  for (const name of selectedSlots.value) {
    slotOverrides[name] = Number(getSlotEffectiveAlpha(name).toFixed(2));
    delete previewAlphas[name];
  }
  emitSlotOverrides();
};

const scanSlots = () => {
  if (!IS_DEV) return;
  selectedSlots.value = new Set();
  lastSelectedIdx = -1;
  batchAlpha.value = 1;
  Object.keys(previewAlphas).forEach((k) => delete previewAlphas[k]);
  Object.keys(slotOverrides).forEach((k) => delete slotOverrides[k]);
  const existingOverrides = props.charInfo?.slotOverrides;
  if (existingOverrides && typeof existingOverrides === "object") {
    for (const [k, v] of Object.entries(existingOverrides)) {
      slotOverrides[k] = typeof v === "object" && v !== null ? { ...v } : v;
    }
  }

  const rawSlots = props.spine?.skeleton?.slots;
  if (!Array.isArray(rawSlots)) {
    slotItems.value = [];
    return;
  }

  const defaultSkin = props.spine?.skeleton?.data?.defaultSkin;
  const items = [];
  for (let i = 0; i < rawSlots.length; i++) {
    const slot = rawSlots[i];
    const name = slot?.data?.name;
    if (!name) continue;

    const activeAtt = slot.getAttachment?.() ?? slot.attachment ?? null;
    let defaultAtt = null;
    if (!activeAtt && defaultSkin) {
      const defName = slot.data?.attachmentName;
      if (defName && typeof defaultSkin.getAttachment === "function") {
        defaultAtt = defaultSkin.getAttachment(i, defName);
      }
      if (!defaultAtt && defaultSkin.attachments?.[i]) {
        const map = defaultSkin.attachments[i];
        const firstKey = Object.keys(map)[0];
        if (firstKey) defaultAtt = map[firstKey];
      }
    }

    const att = activeAtt || defaultAtt;
    const attachmentName = att?.name || slot.data?.attachmentName || "";
    const ctorName = att?.constructor?.name || "";
    const isMesh = Boolean(att && (/mesh/i.test(ctorName) || att.triangles));
    const attachmentType = !att
      ? "None"
      : isMesh
        ? "Mesh"
        : att.region
          ? "Region"
          : ctorName.replace(/Attachment$/i, "") || "Att";
    const regionName = att?.region?.name || att?.path || "";

    items.push({ index: i, name, attachmentName, attachmentType, isMesh, regionName });
  }
  slotItems.value = items;
};

const scanBones = () => {
  if (!IS_DEV) return;
  scanSlots();
  Object.keys(roleMap).forEach((k) => delete roleMap[k]);
  controlMap = {};

  const rawBones = props.spine?.skeleton?.data?.bones;
  if (!Array.isArray(rawBones)) {
    boneNames.value = [];
    boneParentMap.value = {};
    boneChildrenMap.value = {};
    lastBonesSkeletonData = null;
    collapsedBones.clear();
    talkAnims.value = [];
    hasPat2.value = false;
    hasPinch.value = false;
    return;
  }

  const existingMap = {};
  const existingBones = props.charInfo?.bones || {};
  Object.entries(existingBones).forEach(([key, entry]) => {
    seedExistingRole(key, entry, existingMap, controlMap);
  });
  if (typeof props.charInfo?.cameraBone === "string" && props.charInfo.cameraBone) {
    existingMap[props.charInfo.cameraBone] = "camera";
  }
  if (typeof props.charInfo?.panBone === "string" && props.charInfo.panBone) {
    existingMap[props.charInfo.panBone] = "pan";
  }

  const names = [];
  const pMap = {};
  const cMap = { __root__: [] };
  for (const b of rawBones) {
    const name = b?.name;
    if (!name) continue;
    const parentName = b.parent?.name || null;
    names.push(name);
    pMap[name] = parentName;
    const key = parentName || "__root__";
    if (!cMap[key]) cMap[key] = [];
    cMap[key].push(name);
    roleMap[name] = "none";
  }
  for (const [boneName, mappedRole] of Object.entries(existingMap)) {
    if (boneName in roleMap) setBoneRole(boneName, mappedRole, false);
  }
  boneParentMap.value = pMap;
  boneChildrenMap.value = cMap;
  boneNames.value = names;
  const skelData = props.spine?.skeleton?.data ?? null;
  const isNewSkeleton = skelData !== lastBonesSkeletonData;
  lastBonesSkeletonData = skelData;
  if (isNewSkeleton) {
    collapsedBones.clear();
    for (const name of names) {
      if (cMap[name]?.length > 0) collapsedBones.add(name);
    }
  } else {
    for (const name of Array.from(collapsedBones)) {
      if (!(cMap[name]?.length > 0)) collapsedBones.delete(name);
    }
  }
  autoMapRoles(false);
};

watch(() => props.spine, scanBones, { immediate: true });
if (IS_DEV) {
  watch(() => props.charInfo, scanBones);
}

const autoMapBadge = computed(() => {
  const vals = Object.values(roleMap);
  const hasLook = vals.includes("eyeTrack");
  const hasPat = vals.includes("headpat");
  const hasPat2Bone = vals.includes("headpat2");
  const hasCheekBone = vals.includes("cheek");
  const pat2Part = hasPat2.value ? ` | pat2 ${hasPat2Bone ? "✓" : "?"}` : "";
  const cheekPart = hasPinch.value ? ` | cheek ${hasCheekBone ? "✓" : "?"}` : "";
  return `look ${hasLook ? "✓" : "✗"} | pat ${hasPat ? "✓" : "✗"}${pat2Part}${cheekPart} | talk: ${talkAnims.value.length}`;
});

const filteredSlots = computed(() => {
  const q = slotSearch.value.trim().toLowerCase();
  return slotItems.value.filter((s) => {
    if (slotFilter.value === "mesh" && !s.isMesh) return false;
    if (slotFilter.value === "fx" && !/^fx_/i.test(s.name)) return false;
    if (slotFilter.value === "overridden" && !isSlotOverridden(s.name)) return false;
    if (!q) return true;
    return (
      s.name.toLowerCase().includes(q) ||
      s.attachmentName.toLowerCase().includes(q) ||
      s.regionName.toLowerCase().includes(q)
    );
  });
});

const wildcardEntries = computed(() =>
  Object.entries(slotOverrides).filter(([k]) => k.includes("*")),
);

const toggleBoneCollapse = (name) => {
  if (collapsedBones.has(name)) {
    collapsedBones.delete(name);
  } else {
    collapsedBones.add(name);
  }
};

const expandAllBones = () => {
  collapsedBones.clear();
};

const collapseAllBones = () => {
  const cMap = boneChildrenMap.value;
  for (const name of boneNames.value) {
    if (cMap[name]?.length > 0) collapsedBones.add(name);
  }
};

const expandBoneAncestors = (name) => {
  const pMap = boneParentMap.value;
  let p = pMap[name];
  while (p) {
    collapsedBones.delete(p);
    p = pMap[p];
  }
};

const filteredBones = computed(() => {
  const q = searchQuery.value.trim().toLowerCase();
  const pMap = boneParentMap.value;
  const cMap = boneChildrenMap.value;
  let visibleSet = null;
  if (q) {
    visibleSet = new Set();
    for (const n of boneNames.value) {
      if (n.toLowerCase().includes(q)) {
        let cur = n;
        while (cur && !visibleSet.has(cur)) {
          visibleSet.add(cur);
          cur = pMap[cur];
        }
      }
    }
  }
  const rows = [];
  const visited = new Set();
  const dfs = (name, depth) => {
    if (visited.has(name)) return;
    if (visibleSet && !visibleSet.has(name)) return;
    visited.add(name);
    const children = cMap[name] || [];
    const hasChildren = children.length > 0;
    rows.push({
      name,
      depth,
      hasChildren,
      parentName: pMap[name] || null,
    });
    if (hasChildren && (visibleSet || !collapsedBones.has(name))) {
      for (const child of children) {
        dfs(child, depth + 1);
      }
    }
  };
  for (const root of cMap.__root__ || []) {
    dfs(root, 0);
  }
  return rows;
});

const ROLE_COLOR_MAP = {
  camera: "#4fc3f7",
  pan: "#ffd54f",
  eyeTrack: "#64b5f6",
  headpat: "#81c784",
  headpat2: "#4db6ac",
  cheek: "#ffb74d",
  talk: "#e57373",
};

const worldToScreen = (wx, wy, rect) => {
  const m = props.spine?.mvp?.values;
  if (!m || !rect || !rect.width || !rect.height) return null;
  const ndcX = m[0] * wx + m[4] * wy + m[12];
  const ndcY = m[1] * wx + m[5] * wy + m[13];
  return {
    x: rect.left + (ndcX + 1) * 0.5 * rect.width,
    y: rect.top + (1 - ndcY) * 0.5 * rect.height,
  };
};

const boneToScreen = (bone, rect) => worldToScreen(bone.worldX, bone.worldY, rect);

const getBoneSegment = (bone, rect) => {
  const p0 = worldToScreen(bone.worldX, bone.worldY, rect);
  if (!p0) return null;
  const len = bone.data?.length || 0;
  if (len > 0) {
    const p1 = worldToScreen(bone.worldX + bone.a * len, bone.worldY + bone.c * len, rect);
    return { p0, p1, hasLength: true };
  }
  return { p0, p1: null, hasLength: false };
};

const distToSegmentSq = (px, py, x0, y0, x1, y1) => {
  const dx = x1 - x0;
  const dy = y1 - y0;
  const lenSq = dx * dx + dy * dy;
  if (lenSq <= 1e-6) return (px - x0) ** 2 + (py - y0) ** 2;
  const t = Math.max(0, Math.min(1, ((px - x0) * dx + (py - y0) * dy) / lenSq));
  const cx = x0 + t * dx;
  const cy = y0 + t * dy;
  return (px - cx) ** 2 + (py - cy) ** 2;
};

const drawCrosshair = (ctx, pos, label, color) => {
  if (!pos) return;
  ctx.save();
  ctx.strokeStyle = color;
  ctx.fillStyle = color;
  ctx.lineWidth = 1.5;
  ctx.beginPath();
  ctx.arc(pos.x, pos.y, 7, 0, Math.PI * 2);
  ctx.moveTo(pos.x - 13, pos.y);
  ctx.lineTo(pos.x + 13, pos.y);
  ctx.moveTo(pos.x, pos.y - 13);
  ctx.lineTo(pos.x, pos.y + 13);
  ctx.stroke();

  ctx.font = "12px monospace";
  const tx = pos.x + 10;
  const ty = pos.y - 10;
  const w = ctx.measureText(label).width;
  ctx.fillStyle = "rgba(0,0,0,0.75)";
  ctx.fillRect(tx - 2, ty - 11, w + 4, 14);
  ctx.fillStyle = color;
  ctx.fillText(label, tx, ty);
  ctx.restore();
};

const formatBoneLabel = (name) => {
  const role = roleMap[name];
  return role && role !== "none" ? `${name} [${role}]` : name;
};

const renderOverlay = () => {
  if (!IS_DEV) return;
  rafId = requestAnimationFrame(renderOverlay);
  if (!isOpen.value) return;
  const overlay = overlayRef.value;
  if (!overlay) return;
  const w = window.innerWidth;
  const h = window.innerHeight;
  if (overlay.width !== w) overlay.width = w;
  if (overlay.height !== h) overlay.height = h;

  const ctx = overlay.getContext("2d");
  if (!ctx) return;
  ctx.clearRect(0, 0, w, h);

  const skeleton = props.spine?.skeleton;
  const rect = props.canvas?.getBoundingClientRect();
  if (!skeleton || !rect) return;

  if (pickMode.value) {
    ctx.lineCap = "round";
    for (const bone of skeleton.bones) {
      const seg = getBoneSegment(bone, rect);
      if (!seg) continue;
      const name = bone.data.name;
      const isSelected = selectedBoneName.value === name;
      const isHovered = hoveredBoneName.value === name;
      const roleColor = ROLE_COLOR_MAP[roleMap[name]];
      const defaultColor = seg.hasLength
        ? "rgba(239, 68, 68, 0.9)"
        : "rgba(34, 197, 94, 0.95)";
      const color = isSelected
        ? "#ffd54f"
        : isHovered
          ? "#00e5ff"
          : roleColor || defaultColor;

      if (seg.hasLength && seg.p1) {
        ctx.strokeStyle = color;
        ctx.lineWidth = isSelected || isHovered ? 2.4 : 1.6;
        ctx.beginPath();
        ctx.moveTo(seg.p0.x, seg.p0.y);
        ctx.lineTo(seg.p1.x, seg.p1.y);
        ctx.stroke();
      } else {
        ctx.fillStyle = color;
        ctx.beginPath();
        ctx.arc(seg.p0.x, seg.p0.y, isSelected || isHovered ? 3.6 : 2.6, 0, Math.PI * 2);
        ctx.fill();
      }
    }
  }

  if (hoveredBoneName.value && hoveredBoneName.value !== selectedBoneName.value) {
    const hb = skeleton.findBone(hoveredBoneName.value);
    if (hb) drawCrosshair(ctx, boneToScreen(hb, rect), formatBoneLabel(hb.data.name), "#00e5ff");
  }
  if (selectedBoneName.value) {
    const sb = skeleton.findBone(selectedBoneName.value);
    if (sb) drawCrosshair(ctx, boneToScreen(sb, rect), formatBoneLabel(sb.data.name), "#ffd54f");
  }
  drawHoveredSlotMesh(ctx, skeleton, rect);
};

const drawHoveredSlotMesh = (ctx, skeleton, rect) => {
  if (!hoveredSlotName.value) return;
  const slot = skeleton.findSlot(hoveredSlotName.value);
  const att = slot?.getAttachment?.() ?? slot?.attachment;
  const spineApi = window.spine;
  if (!slot || !att || !spineApi) return;

  let len = 0;
  let hullPts = 0;
  let tris = null;
  if (att instanceof spineApi.RegionAttachment) {
    len = 8;
    att.computeWorldVertices(slot, slotVertsScratch, 0, 2);
    hullPts = 4;
  } else if (att instanceof spineApi.MeshAttachment) {
    len = att.worldVerticesLength || 0;
    if (len < 4) return;
    att.computeWorldVertices(slot, 0, len, slotVertsScratch, 0, 2);
    hullPts = Math.floor((att.hullLength || 0) / 2);
    tris = att.triangles;
  } else {
    return;
  }

  const pts = [];
  let minX = Infinity;
  let minY = Infinity;
  for (let i = 0; i < len; i += 2) {
    const p = worldToScreen(slotVertsScratch[i], slotVertsScratch[i + 1], rect);
    if (!p) return;
    pts.push(p);
    if (p.x < minX) minX = p.x;
    if (p.y < minY) minY = p.y;
  }
  if (pts.length < 3) return;

  ctx.save();
  ctx.fillStyle = "rgba(0, 229, 255, 0.18)";
  ctx.strokeStyle = "#00e5ff";
  ctx.lineWidth = 1.5;

  if (tris && tris.length >= 3) {
    ctx.beginPath();
    for (let i = 0; i < tris.length; i += 3) {
      const a = pts[tris[i]];
      const b = pts[tris[i + 1]];
      const c = pts[tris[i + 2]];
      if (!a || !b || !c) continue;
      ctx.moveTo(a.x, a.y);
      ctx.lineTo(b.x, b.y);
      ctx.lineTo(c.x, c.y);
      ctx.closePath();
    }
    ctx.fill();
  }

  const outlineCount = hullPts >= 3 && hullPts <= pts.length ? hullPts : 0;
  if (outlineCount >= 3) {
    ctx.beginPath();
    ctx.moveTo(pts[0].x, pts[0].y);
    for (let i = 1; i < outlineCount; i++) ctx.lineTo(pts[i].x, pts[i].y);
    ctx.closePath();
    if (!tris) ctx.fill();
    ctx.stroke();
  } else if (tris && tris.length >= 3) {
    ctx.lineWidth = 0.8;
    ctx.stroke();
  }

  ctx.font = "11px monospace";
  const label = slot.data.name;
  const tw = ctx.measureText(label).width;
  const lx = minX;
  const ly = Math.max(14, minY - 4);
  ctx.fillStyle = "rgba(0, 0, 0, 0.78)";
  ctx.fillRect(lx - 2, ly - 11, tw + 4, 14);
  ctx.fillStyle = "#00e5ff";
  ctx.fillText(label, lx, ly);
  ctx.restore();
};

const findNearestBone = (clientX, clientY) => {
  const skeleton = props.spine?.skeleton;
  const rect = props.canvas?.getBoundingClientRect();
  if (!skeleton || !rect) return null;

  let nearest = null;
  let bestDistSq = Infinity;
  for (const bone of skeleton.bones) {
    const seg = getBoneSegment(bone, rect);
    if (!seg) continue;
    const d2 =
      seg.hasLength && seg.p1
        ? distToSegmentSq(clientX, clientY, seg.p0.x, seg.p0.y, seg.p1.x, seg.p1.y)
        : (seg.p0.x - clientX) ** 2 + (seg.p0.y - clientY) ** 2;
    if (d2 < bestDistSq) {
      bestDistSq = d2;
      nearest = bone;
    }
  }
  return nearest;
};

const onStagePointerMove = (e) => {
  if (!pickMode.value) return;
  const nearest = findNearestBone(e.clientX, e.clientY);
  hoveredBoneName.value = nearest?.data?.name || "";
};

const onStagePointerDown = async (e) => {
  if (!pickMode.value) return;
  e.preventDefault();
  e.stopPropagation();
  const nearest = findNearestBone(e.clientX, e.clientY);
  const name = nearest?.data?.name;
  if (!name) return;

  selectedBoneName.value = name;
  expandBoneAncestors(name);
  if (searchQuery.value && !name.toLowerCase().includes(searchQuery.value.trim().toLowerCase())) {
    searchQuery.value = "";
  }
  await nextTick();
  const selector = `[data-bone="${CSS.escape(name)}"]`;
  listRef.value?.querySelector(selector)?.scrollIntoView({ block: "nearest" });
};

const buildInfoEntry = () => {
  const nextBones = {};
  const defaultRotControl =
    boneNames.value.find((b) => /^touch_point_rot$/i.test(b)) || null;
  let cameraBone = null;
  let panBone = null;
  for (const name of boneNames.value) {
    const role = roleMap[name];
    if (!role || role === "none") continue;
    if (role === "camera") {
      if (!cameraBone) cameraBone = name;
      continue;
    }
    if (role === "pan") {
      if (!panBone) panBone = name;
      continue;
    }
    const entry = controlMap[name] ? { hitbox: name, control: controlMap[name] } : name;
    if (role === "headpat" && !nextBones.pat1) nextBones.pat1 = entry;
    else if (role === "headpat2" && !nextBones.pat2) {
      nextBones.pat2 = controlMap[name]
        ? { hitbox: name, control: controlMap[name] }
        : defaultRotControl && defaultRotControl !== name
          ? { hitbox: name, control: defaultRotControl }
          : name;
    }
    else if (role === "cheek" && !nextBones.cheek) nextBones.cheek = entry;
    else if (role === "eyeTrack" && !nextBones.look) nextBones.look = entry;
    else if (role === "talk" && !nextBones.talk) nextBones.talk = entry;
  }

  const sid = props.charSid || "default";
  const {
    physicsBones: _omitP,
    slotOverrides: _omitS,
    cameraBone: _omitCam,
    panBone: _omitPan,
    ...restCharInfo
  } = props.charInfo || {};
  const cleanOverrides = { ...slotOverrides };
  return {
    sid,
    entry: {
      ...restCharInfo,
      ...(cameraBone ? { cameraBone } : {}),
      ...(panBone ? { panBone } : {}),
      ...(Object.keys(cleanOverrides).length ? { slotOverrides: cleanOverrides } : {}),
      bones: nextBones,
    },
  };
};

const copyInfoJson = async () => {
  const { sid, entry } = buildInfoEntry();
  const json = JSON.stringify({ [sid]: entry }, null, 2);

  try {
    await navigator.clipboard.writeText(json);
  } catch {
    const ta = document.createElement("textarea");
    ta.value = json;
    document.body.appendChild(ta);
    ta.select();
    document.execCommand("copy");
    document.body.removeChild(ta);
  }
  flashCopyStatus("Copied!");
};

const saveInfoJson = async () => {
  const { sid, entry } = buildInfoEntry();
  let existing = {};
  try {
    const res = await fetch("./info.json", { cache: "no-store" });
    if (res.ok) existing = await res.json();
  } catch (_) {}
  const targetKey = existing[sid] ? sid : "default";
  const prevTarget =
    existing[targetKey] && typeof existing[targetKey] === "object" ? { ...existing[targetKey] } : {};
  if (!entry.cameraBone) delete prevTarget.cameraBone;
  if (!entry.panBone) delete prevTarget.panBone;
  if (!entry.slotOverrides) delete prevTarget.slotOverrides;
  const merged = { ...existing, [targetKey]: { ...prevTarget, ...entry } };
  const result = await saveDevFile("info.json", { content: merged });
  flashCopyStatus(result.ok ? "Saved info.json!" : `Save failed: ${result.error}`);
};

const activeTrack = ref(0);
const animLoop = ref(true);
const pureMode = ref(false);
const animSearch = ref("");
const animFilter = ref("all");
const trackState = reactive({ name: "", time: 0, duration: 0, paused: false });
let animPollTimer = null;

const subEntries = ref([]);
const subPinned = ref(false);
const lastSubIdx = ref(-1);

const flashCopyStatus = (msg = "Copied!") => {
  clearTimeout(statusTimer);
  copyStatus.value = msg;
  statusTimer = setTimeout(() => {
    copyStatus.value = "";
  }, 2000);
};

const copyText = (text, msg = "Copied!") => {
  navigator.clipboard?.writeText(String(text)).then(() => flashCopyStatus(msg));
};

const mappedAnimSet = computed(() => {
  const set = new Set();
  const collect = (node) => {
    if (!node) return;
    if (Array.isArray(node)) {
      node.forEach(collect);
    } else if (typeof node === "object") {
      if (typeof node.name === "string" && node.name !== "None") {
        set.add(node.name.toLowerCase());
      }
      Object.values(node).forEach(collect);
    }
  };
  collect(props.playRule);
  return set;
});

const animItems = computed(() => {
  const rawAnims = props.spine?.skeleton?.data?.animations || [];
  const mapped = mappedAnimSet.value;
  return rawAnims.map((a) => ({
    name: a.name,
    duration: Number(a.duration || 0),
    mapped: mapped.has(a.name.toLowerCase()) || /^Talk_\d+(_[AM])?$/i.test(a.name),
  }));
});

const filteredAnims = computed(() => {
  const q = animSearch.value.trim().toLowerCase();
  return animItems.value.filter((item) => {
    if (animFilter.value === "mapped" && !item.mapped) return false;
    if (animFilter.value === "unmapped" && item.mapped) return false;
    return !q || item.name.toLowerCase().includes(q);
  });
});

const syncTrackState = () => {
  const s = props.devControls?.devGetTrackTime?.(activeTrack.value);
  if (s) {
    trackState.name = s.name || "";
    trackState.time = Number(s.time || 0);
    trackState.duration = Number(s.duration || 0);
    trackState.paused = Boolean(s.paused);
    if (!isEditingTime.value) {
      manualTimeInput.value = trackState.time.toFixed(3);
    }
  }
};

const stopAnimPoll = () => {
  if (animPollTimer !== null) {
    cancelAnimationFrame(animPollTimer);
    animPollTimer = null;
  }
};

const startAnimPoll = () => {
  stopAnimPoll();
  if (!IS_DEV || !isOpen.value || (!timelineOpen.value && activeTab.value !== "anims")) return;
  const tick = () => {
    if (!document.hidden) syncTrackState();
    animPollTimer = requestAnimationFrame(tick);
  };
  animPollTimer = requestAnimationFrame(tick);
};

const playAnimRow = (name) => {
  setPureModeState(true);
  props.devControls?.devPlayAnim?.(activeTrack.value, name, animLoop.value);
  syncTrackState();
};

const toggleTrackPause = () => {
  props.devControls?.devSetPaused?.(activeTrack.value, !trackState.paused);
  syncTrackState();
};

const seekTrackTo = (sec, autoPause = false) => {
  const maxDur = Math.max(0, Number(trackState.duration) || 0);
  const num = Number(sec);
  const clamped = Number.isFinite(num) ? Math.max(0, Math.min(maxDur, num)) : 0;
  if (autoPause && !trackState.paused) {
    props.devControls?.devSetPaused?.(activeTrack.value, true);
  }
  props.devControls?.devSeekAnim?.(activeTrack.value, clamped);
  syncTrackState();
};

const stepTrackTime = (deltaSec) => {
  seekTrackTo(trackState.time + deltaSec, true);
};

const onScrubInput = (val) => {
  seekTrackTo(Number(val), true);
};

const introCutMarkers = computed(() => {
  const cuts = props.charInfo?.introCuts;
  const dur = trackState.duration;
  if (!Array.isArray(cuts) || cuts.length === 0 || !dur) return [];
  const markers = cuts.map((c, i) => ({
    label: String(i + 1),
    time: c.start,
    title: `${c.name} (${c.start.toFixed(2)}s)`,
  }));
  const last = cuts[cuts.length - 1];
  if (last && last.end <= dur + 0.5) {
    markers.push({
      label: "End",
      time: Math.min(dur, last.end),
      title: `Intro FX End (${last.end.toFixed(2)}s)`,
    });
  }
  return markers;
});

const onManualTimeFocus = () => {
  isEditingTime.value = true;
};

const commitManualTime = () => {
  const parsed = Number(manualTimeInput.value);
  isEditingTime.value = false;
  if (Number.isFinite(parsed)) {
    seekTrackTo(parsed, true);
  } else {
    manualTimeInput.value = trackState.time.toFixed(3);
  }
};

const clearTrackOne = () => {
  props.devControls?.devClearTrack?.(1);
  syncTrackState();
};

const resetIdleAnim = () => {
  setPureModeState(false);
  props.devControls?.devResetIdle?.();
  syncTrackState();
};

const setPureModeState = (enabled) => {
  const next = Boolean(enabled);
  if (pureMode.value === next) return;
  pureMode.value = next;
  props.devControls?.devSetPureMode?.(next);
};

const togglePureMode = () => {
  setPureModeState(!pureMode.value);
};

watch(
  [() => props.subtitles, () => props.charSid],
  ([list]) => {
    subEntries.value = Array.isArray(list)
      ? list.map((item) => ({
          anim: item?.anim || "",
          file: item?.file || "",
          subtitle: item?.subtitle || "",
          append: Boolean(item?.append),
        }))
      : [];
    lastSubIdx.value = -1;
  },
  { immediate: true },
);

const getPrevSubText = (idx, entry) => {
  if (!entry?.append || idx <= 0) return "";
  return subEntries.value[idx - 1]?.subtitle || "";
};

const previewSubRow = (idx, withAudio = true) => {
  const entry = subEntries.value[idx];
  if (!entry) return;
  lastSubIdx.value = idx;
  props.devControls?.devPreviewSubtitle?.({
    text: entry.subtitle,
    prevText: getPrevSubText(idx, entry),
    file: withAudio ? entry.file : "",
    pin: subPinned.value,
  });
};

const toggleSubPin = () => {
  subPinned.value = !subPinned.value;
  if (lastSubIdx.value >= 0 && subEntries.value[lastSubIdx.value]) {
    previewSubRow(lastSubIdx.value, false);
  }
};

const addSubLine = () => {
  const sidLower = String(props.charSid || "ch0000").toLowerCase();
  subEntries.value.push({
    anim: "Talk_01",
    file: `${sidLower}_memoriallobby_1_1.ogg`,
    subtitle: "",
    append: false,
  });
};

const buildSubtitlesRows = () =>
  subEntries.value.map((item) => {
    const out = {
      anim: item.anim,
      file: item.file,
      subtitle: item.subtitle,
    };
    if (item.append) out.append = true;
    return out;
  });

const copySubtitlesJson = () => {
  const key = props.charSid || "default";
  copyText(JSON.stringify({ [key]: buildSubtitlesRows() }, null, 2));
};

const saveSubtitlesJson = async () => {
  const key = props.charSid || "default";
  let existing = {};
  try {
    const res = await fetch("./subtitles.json", { cache: "no-store" });
    if (res.ok) existing = await res.json();
  } catch (_) {}
  const targetKey = existing[key] ? key : "default";
  const merged = { ...existing, [targetKey]: buildSubtitlesRows() };
  const result = await saveDevFile("subtitles.json", { content: merged });
  flashCopyStatus(result.ok ? "Saved subtitles.json!" : `Save failed: ${result.error}`);
};

const clonePlain = (v) => JSON.parse(JSON.stringify(v));

const editablePlayRule = ref({});
const playRuleExpanded = ref(true);
watch(
  () => props.playRule,
  (val) => {
    editablePlayRule.value = val && typeof val === "object" ? clonePlain(val) : {};
  },
  { immediate: true },
);

const NON_INTERACTIVE_RULE_KEYS = new Set(["start", "idle", "home", "idle_r", "additionalanim"]);
const INTERACTIVE_ORDER = ["pat1", "pat", "pat2", "look", "cheek", "chin", "pinch"];

const formatRuleGroupHeader = (key, subKey) => {
  const displayKey = key === "pat1" ? "pat" : key === "chin" ? "cheek" : key;
  if (subKey === "main") return `start ${displayKey}`;
  if (subKey === "after") return `end ${displayKey}`;
  return `${displayKey} ${subKey}`;
};

const detectAMPairs = (arr) => {
  const byStem = new Map();
  arr.forEach((entry, idx) => {
    const m = String(entry?.name || "").match(/^(.+)_([AM])$/i);
    if (!m) return;
    const stem = m[1];
    const suffix = m[2].toUpperCase();
    if (!byStem.has(stem)) byStem.set(stem, {});
    byStem.get(stem)[suffix] = { idx, entry };
  });
  const pairs = [];
  for (const [stem, pair] of byStem.entries()) {
    if (pair.A && pair.M) {
      pairs.push({ stem, idxA: pair.A.idx, idxM: pair.M.idx });
    }
  }
  return pairs;
};

const interactiveRuleGroups = computed(() => {
  const ruleObj = editablePlayRule.value;
  if (!ruleObj || typeof ruleObj !== "object") return [];
  const allKeys = Object.keys(ruleObj).filter(
    (k) => !NON_INTERACTIVE_RULE_KEYS.has(k) && ruleObj[k] && typeof ruleObj[k] === "object",
  );
  const orderedKeys = [
    ...INTERACTIVE_ORDER.filter((k) => allKeys.includes(k)),
    ...allKeys.filter((k) => !INTERACTIVE_ORDER.includes(k)),
  ];
  const groups = [];
  for (const key of orderedKeys) {
    const section = ruleObj[key];
    const subKeys = Object.keys(section).filter(
      (sk) => Array.isArray(section[sk]) && section[sk].length > 0,
    );
    const orderedSubs = [
      ...["main", "after"].filter((sk) => subKeys.includes(sk)),
      ...subKeys.filter((sk) => sk !== "main" && sk !== "after"),
    ];
    for (const subKey of orderedSubs) {
      const arr = section[subKey];
      const entries = arr.filter((e) => e && typeof e === "object" && e.name && e.name !== "None");
      if (!entries.length) continue;
      groups.push({
        id: `${key}.${subKey}`,
        key,
        subKey,
        header: formatRuleGroupHeader(key, subKey),
        arr,
        entries,
        pairs: detectAMPairs(arr),
      });
    }
  }
  return groups;
});

const totalAMPairs = computed(() =>
  interactiveRuleGroups.value.reduce((sum, g) => sum + g.pairs.length, 0),
);

const startIdleFadeRows = computed(() => {
  const rows = [];
  const rule = editablePlayRule.value;
  const homeMain = Array.isArray(rule?.home?.main) ? rule.home.main : null;
  const startEntry =
    rule?.start?.find((e) => e && (e.slot ?? 0) === 0) ||
    homeMain?.find((e) => e && (e.slot ?? 0) === 0 && (e.loop === false || /^start/i.test(e.name || "")));
  if (startEntry) {
    rows.push({ id: "start-fadeOut", label: "start fadeOut", effectKey: "fadeOut", entry: startEntry });
  }
  const idleEntry =
    rule?.idle?.find((e) => e && (e.slot ?? 0) === 0) ||
    homeMain?.find((e) => e && e !== startEntry && (e.slot ?? 0) === 0 && (e.loop !== false || /^idle/i.test(e.name || "")));
  if (idleEntry) {
    rows.push({ id: "idle-fadeIn", label: "idle fadeIn", effectKey: "fadeIn", entry: idleEntry });
  }
  return rows;
});

const toggleFadeEffect = (entry, effectKey, enabled) => {
  if (!entry) return;
  if (enabled) {
    if (!entry.effect || typeof entry.effect !== "object") entry.effect = {};
    entry.effect[effectKey] = {
      delay: 0,
      duration: 0.2,
      color: "#FFFFFF",
      ...(entry.effect[effectKey] || {}),
    };
  } else if (entry.effect) {
    delete entry.effect[effectKey];
    if (Object.keys(entry.effect).length === 0) delete entry.effect;
  }
  props.devControls?.devApplyPlayRule?.(editablePlayRule.value);
};

const updateFadeEffectField = (entry, effectKey, field, rawVal) => {
  if (!entry?.effect?.[effectKey]) return;
  entry.effect[effectKey][field] = Math.round(Math.max(0, Number(rawVal) || 0) * 1000) / 1000;
  props.devControls?.devApplyPlayRule?.(editablePlayRule.value);
};

const updateFadeEffectColor = (entry, effectKey, rawVal, fallbackOnEmpty = false) => {
  if (!entry?.effect?.[effectKey]) return;
  const trimmed = String(rawVal ?? "").trim();
  if (!trimmed && fallbackOnEmpty) {
    entry.effect[effectKey].color = "#FFFFFF";
  } else if (/^#?([0-9a-f]{3}|[0-9a-f]{6}|[0-9a-f]{8})$/i.test(trimmed)) {
    entry.effect[effectKey].color = `#${trimmed.replace(/^#/, "").toUpperCase()}`;
  } else {
    entry.effect[effectKey].color = trimmed;
  }
  props.devControls?.devApplyPlayRule?.(editablePlayRule.value);
};

const updateRuleEntrySlot = (entry, rawVal) => {
  if (!entry) return;
  entry.slot = Math.max(0, Math.floor(Number(rawVal) || 0));
  props.devControls?.devApplyPlayRule?.(editablePlayRule.value);
};

const swapAMPairInArray = (arr, idxA, idxM) => {
  const itemA = arr[idxA];
  const itemM = arr[idxM];
  if (!itemA || !itemM) return;
  const prevSlotA = itemA.slot;
  itemA.slot = itemM.slot;
  itemM.slot = prevSlotA;
  arr[idxA] = itemM;
  arr[idxM] = itemA;
};

const swapGroupAMPairs = (group) => {
  if (!group?.pairs?.length) return;
  for (const p of group.pairs) swapAMPairInArray(group.arr, p.idxA, p.idxM);
  props.devControls?.devApplyPlayRule?.(editablePlayRule.value);
  flashCopyStatus(`Swapped ${group.header}`);
};

const swapAllAMPairs = () => {
  let count = 0;
  for (const g of interactiveRuleGroups.value) {
    for (const p of g.pairs) {
      swapAMPairInArray(g.arr, p.idxA, p.idxM);
      count += 1;
    }
  }
  if (!count) return;
  props.devControls?.devApplyPlayRule?.(editablePlayRule.value);
  flashCopyStatus(`Swapped ${count} _A/_M pairs`);
};

const savePlayRuleJson = async () => {
  try {
    let existing = {};
    try {
      const res = await fetch("./playRule.json", { cache: "no-store" });
      if (res.ok) existing = await res.json();
    } catch (_) {}
    const sid = String(props.charSid || "default");
    const infoSid = String(props.charInfo?.sid || "");
    const resId = String(props.charInfo?.resourceId || "");
    const targetKey =
      (sid !== "default" && existing[sid] ? sid : null) ||
      (infoSid && existing[infoSid] ? infoSid : null) ||
      (resId && existing[resId] ? resId : null) ||
      (sid !== "default" ? sid : "default");
    const prevTarget = existing[targetKey] && typeof existing[targetKey] === "object" ? existing[targetKey] : {};
    const nextCharRule = clonePlain(prevTarget);
    for (const key of Object.keys(editablePlayRule.value)) {
      if (NON_INTERACTIVE_RULE_KEYS.has(key) || editablePlayRule.value[key] == null) continue;
      if (key === "pat1" && "pat" in prevTarget && !("pat1" in prevTarget)) {
        nextCharRule.pat = clonePlain(editablePlayRule.value.pat1);
        continue;
      }
      if (key === "cheek" && "chin" in prevTarget && !("cheek" in prevTarget)) {
        nextCharRule.chin = clonePlain(editablePlayRule.value.cheek);
        continue;
      }
      nextCharRule[key] = clonePlain(editablePlayRule.value[key]);
    }
    if (Array.isArray(editablePlayRule.value.start)) {
      nextCharRule.start = clonePlain(editablePlayRule.value.start);
    }
    if (Array.isArray(editablePlayRule.value.idle)) {
      nextCharRule.idle = clonePlain(editablePlayRule.value.idle);
    }
    const merged = { ...existing, [targetKey]: nextCharRule };
    const result = await saveDevFile("playRule.json", { content: merged });
    flashCopyStatus(result.ok ? "Saved playRule.json!" : `Save failed: ${result.error}`);
  } catch (err) {
    flashCopyStatus(`Save failed: ${err?.message || err}`);
  }
};

const setCanvasZoom = (val) => {
  const num = Number(val);
  const next = Number.isFinite(num) ? Math.max(0.25, Math.min(2.0, Math.round(num * 100) / 100)) : 1;
  canvasZoom.value = next;
  props.devControls?.devSetCanvasZoom?.(next);
};

const stepCanvasZoom = (delta) => setCanvasZoom(canvasZoom.value + delta);

watch(activeTab, () => {
  hoveredSlotName.value = "";
});

const closePanel = () => {
  if (props.hybridMode) {
    emit("request-close");
    return;
  }
  isOpen.value = false;
  pickMode.value = false;
  hoveredSlotName.value = "";
  setCanvasZoom(1);
  emit("update:active-fx-debug", null);
  emit("update:viewport-insets", { left: 0, right: 0, bottom: 0 });
};

const onKeyDown = (e) => {
  const tag = e.target?.tagName;
  if (tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT" || e.target?.isContentEditable) {
    return;
  }
  if (e.altKey && (e.key === "b" || e.key === "B")) {
    e.preventDefault();
    if (props.hybridMode) {
      emit("request-close");
      return;
    }
    isOpen.value = !isOpen.value;
    if (!isOpen.value) {
      pickMode.value = false;
      hoveredSlotName.value = "";
      setCanvasZoom(1);
      emit("update:active-fx-debug", null);
      emit("update:viewport-insets", { left: 0, right: 0, bottom: 0 });
    }
    return;
  }
  if (!e.altKey && !e.ctrlKey && !e.metaKey) {
    if (e.key === "b" || e.key === "B") {
      e.preventDefault();
      if (isOpen.value && drawerExpanded.value && activeTab.value === "bokeh") {
        activeTab.value = "bones";
      } else {
        isOpen.value = true;
        drawerExpanded.value = true;
        activeTab.value = "bokeh";
      }
    } else if (e.key === "g" || e.key === "G") {
      e.preventDefault();
      if (isOpen.value && drawerExpanded.value && activeTab.value === "glitter") {
        activeTab.value = "bones";
      } else {
        isOpen.value = true;
        drawerExpanded.value = true;
        activeTab.value = "glitter";
      }
    }
  }
};

const timelineRef = ref(null);
const RAIL_WIDTH = 44;
const dockSide = ref("left");
const drawerExpanded = ref(true);
const drawerWidth = ref(380);
const timelineOpen = ref(true);
const isResizing = ref(false);
const isEditingTime = ref(false);
const manualTimeInput = ref("0.000");
let drawerResizeDrag = null;

watch(
  [isOpen, drawerExpanded, activeTab],
  () => {
    emit("update:active-tab", isOpen.value && drawerExpanded.value ? activeTab.value : null);
  },
  { immediate: true },
);

watch([isOpen, activeTab, activeTrack, timelineOpen], startAnimPoll, { immediate: true });

const activeFxDebug = computed(() =>
  !IS_DEV || !isOpen.value || !drawerExpanded.value
    ? null
    : activeTab.value === "bokeh"
      ? "bokeh"
      : activeTab.value === "glitter"
        ? "glitter"
        : null,
);
let fxDebugToken = 0;
watch(
  activeFxDebug,
  async (val) => {
    const token = ++fxDebugToken;
    if (!val) {
      emit("update:active-fx-debug", null);
      return;
    }
    await nextTick();
    if (token !== fxDebugToken || activeFxDebug.value !== val) return;
    const selector = val === "bokeh" ? "#dbp-bokeh-mount" : "#dbp-glitter-mount";
    if (document.querySelector(selector)) {
      emit("update:active-fx-debug", val);
    }
  },
  { immediate: true },
);

const TAB_TITLES = {
  bones: "Bones",
  slots: "Meshes / Slots",
  anims: "Animations",
  playrule: "PlayRule",
  subtitles: "Subtitles",
  bokeh: "Bokeh",
  glitter: "Glitter",
  postprocess: "Post-Processing",
  preview: "Capture Preview",
  json: "Raw JSON",
};
const tabTitle = computed(() => TAB_TITLES[activeTab.value] || "Lobby DevTools");

const ghostResizeX = ref(null);

const clampDrawerWidth = (w) => {
  const maxW = Math.max(280, Math.min(680, Math.floor(window.innerWidth * 0.8)));
  return Math.max(280, Math.min(maxW, Math.round(w)));
};

const sideOffsetPx = computed(() =>
  drawerExpanded.value ? RAIL_WIDTH + drawerWidth.value : RAIL_WIDTH,
);
const dockStyle = computed(() => (props.topOffset > 0 ? { top: `${props.topOffset}px` } : {}));
const drawerStyle = computed(() => ({ width: `${drawerWidth.value}px` }));
const timelineStyle = computed(() =>
  dockSide.value === "left"
    ? { left: `${sideOffsetPx.value}px`, right: "0px" }
    : { left: "0px", right: `${sideOffsetPx.value}px` },
);

const onRailTabClick = (tabKey) => {
  if (activeTab.value === tabKey) {
    drawerExpanded.value = !drawerExpanded.value;
  } else {
    activeTab.value = tabKey;
    drawerExpanded.value = true;
  }
};

const openTab = (tabKey) => {
  activeTab.value = tabKey;
  drawerExpanded.value = true;
  isOpen.value = true;
};

defineExpose({ openTab });

const toggleDockSide = () => {
  dockSide.value = dockSide.value === "left" ? "right" : "left";
};

const onDrawerResizeMove = (e) => {
  if (!drawerResizeDrag) return;
  const dx = e.clientX - drawerResizeDrag.startX;
  const nextW = clampDrawerWidth(
    dockSide.value === "left"
      ? drawerResizeDrag.startW + dx
      : drawerResizeDrag.startW - dx,
  );
  if (props.hybridMode) {
    drawerResizeDrag.pendingW = nextW;
    ghostResizeX.value = RAIL_WIDTH + nextW;
  } else {
    drawerWidth.value = nextW;
  }
};

const stopDrawerResize = () => {
  if (props.hybridMode && drawerResizeDrag && typeof drawerResizeDrag.pendingW === "number") {
    drawerWidth.value = clampDrawerWidth(drawerResizeDrag.pendingW);
  }
  ghostResizeX.value = null;
  drawerResizeDrag = null;
  isResizing.value = false;
  window.removeEventListener("pointermove", onDrawerResizeMove);
  window.removeEventListener("pointerup", stopDrawerResize);
  window.removeEventListener("pointercancel", stopDrawerResize);
};

const onDrawerResizeDown = (e) => {
  e.preventDefault();
  e.stopPropagation();
  isResizing.value = true;
  drawerResizeDrag = {
    startX: e.clientX,
    startW: drawerWidth.value,
    pendingW: drawerWidth.value,
  };
  if (props.hybridMode) {
    ghostResizeX.value = RAIL_WIDTH + drawerWidth.value;
  }
  try {
    e.currentTarget?.setPointerCapture?.(e.pointerId);
  } catch (_) {}
  window.addEventListener("pointermove", onDrawerResizeMove);
  window.addEventListener("pointerup", stopDrawerResize);
  window.addEventListener("pointercancel", stopDrawerResize);
};

if (IS_DEV) {
  watch([pickMode, selectedBoneName, hoveredBoneName, hoveredSlotName], () => {
    props.devControls?.devSetOverlay?.({
      showBones: pickMode.value,
      selectedBone: selectedBoneName.value,
      hoveredBone: hoveredBoneName.value,
      hoveredSlot: hoveredSlotName.value,
    });
  });

  watch(
    () => props.externalSelectedBone,
    (bn) => {
      if (!props.hybridMode || !bn || bn === selectedBoneName.value) return;
      selectedBoneName.value = bn;
      expandBoneAncestors(bn);
      nextTick(() => {
        const el = listRef.value?.querySelector(`[data-bone="${CSS.escape(bn)}"]`);
        el?.scrollIntoView({ block: "nearest" });
      });
    },
  );
}

const emitViewportInsets = () => {
  if (!IS_DEV || !isOpen.value) {
    emit("update:viewport-insets", { left: 0, right: 0, bottom: 0 });
    return;
  }
  const sideW = RAIL_WIDTH + (drawerExpanded.value ? drawerWidth.value : 0);
  const bottom = timelineOpen.value ? (timelineRef.value?.offsetHeight || 74) : 0;
  emit("update:viewport-insets", {
    left: dockSide.value === "left" ? sideW : 0,
    right: dockSide.value === "right" ? sideW : 0,
    bottom,
  });
};

watch(
  [isOpen, dockSide, drawerExpanded, drawerWidth, timelineOpen],
  ([open]) => {
    if (!IS_DEV || !open) {
      emit("update:viewport-insets", { left: 0, right: 0, bottom: 0 });
      return;
    }
    nextTick(emitViewportInsets);
  },
  { immediate: true },
);

const onWindowResize = () => {
  drawerWidth.value = clampDrawerWidth(drawerWidth.value);
  emitViewportInsets();
};

onMounted(() => {
  if (!IS_DEV) return;
  window.addEventListener("keydown", onKeyDown);
  window.addEventListener("resize", onWindowResize);
  if (!props.hybridMode) {
    rafId = requestAnimationFrame(renderOverlay);
  }
  nextTick(emitViewportInsets);
});

onUnmounted(() => {
  window.removeEventListener("keydown", onKeyDown);
  window.removeEventListener("resize", onWindowResize);
  stopDrawerResize();
  if (rafId !== null) cancelAnimationFrame(rafId);
  stopAnimPoll();
  clearTimeout(statusTimer);
  setCanvasZoom(1);
  props.devControls?.devSetPureMode?.(false);
  emit("update:viewport-insets", { left: 0, right: 0, bottom: 0 });
  emit("update:active-fx-debug", null);
});
</script>

<template>
  <template v-if="IS_DEV">
    <canvas
      v-if="isOpen && !hybridMode"
      ref="overlayRef"
      class="dbp-overlay"
      :style="{
        pointerEvents: pickMode ? 'auto' : 'none',
        cursor: pickMode ? 'crosshair' : 'default',
      }"
      @pointermove="onStagePointerMove"
      @pointerdown="onStagePointerDown"
    />

    <div
      v-if="hybridMode && ghostResizeX !== null"
      class="dbp-ghost-splitter"
      :style="{ left: `${ghostResizeX}px`, top: `${topOffset}px` }"
    />

    <button
      v-if="!isOpen && !hybridMode"
      type="button"
      class="dbp-pill"
      title="Open Lobby DevTools (Alt+B)"
      @click="isOpen = true"
    >
      Lobby DevTools
    </button>

    <aside
      v-else-if="isOpen"
      class="dbp-dock"
      :class="[`is-${dockSide}`, { 'is-collapsed': !drawerExpanded, 'is-resizing': isResizing }]"
      :style="dockStyle"
    >
      <nav class="dbp-rail" aria-label="Lobby DevTools Navigation">
        <div class="dbp-rail-tabs">
          <button
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': activeTab === 'bones' && drawerExpanded, 'is-selected-tab': activeTab === 'bones' }"
            title="Bones"
            aria-label="Bones"
            @click="onRailTabClick('bones')"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <circle cx="7" cy="7" r="2.5" />
              <circle cx="17" cy="17" r="2.5" />
              <path d="M8.8 8.8l6.4 6.4" />
            </svg>
          </button>

          <button
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': activeTab === 'slots' && drawerExpanded, 'is-selected-tab': activeTab === 'slots' }"
            title="Meshes / Slots"
            aria-label="Meshes / Slots"
            @click="onRailTabClick('slots')"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <path d="M12 3l8 4.5-8 4.5-8-4.5L12 3z" />
              <path d="M4 12l8 4.5 8-4.5" />
              <path d="M4 16.5l8 4.5 8-4.5" />
            </svg>
          </button>

          <button
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': activeTab === 'anims' && drawerExpanded, 'is-selected-tab': activeTab === 'anims' }"
            title="Animations"
            aria-label="Animations"
            @click="onRailTabClick('anims')"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <polygon points="7 5 19 12 7 19 7 5" />
            </svg>
          </button>

          <button
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': activeTab === 'playrule' && drawerExpanded, 'is-selected-tab': activeTab === 'playrule' }"
            title="PlayRule"
            aria-label="PlayRule"
            @click="onRailTabClick('playrule')"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <line x1="4" y1="6" x2="20" y2="6" />
              <circle cx="9" cy="6" r="2" fill="currentColor" />
              <line x1="4" y1="12" x2="20" y2="12" />
              <circle cx="15" cy="12" r="2" fill="currentColor" />
              <line x1="4" y1="18" x2="20" y2="18" />
              <circle cx="10" cy="18" r="2" fill="currentColor" />
            </svg>
          </button>

          <button
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': activeTab === 'subtitles' && drawerExpanded, 'is-selected-tab': activeTab === 'subtitles' }"
            title="Subtitles"
            aria-label="Subtitles"
            @click="onRailTabClick('subtitles')"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <path d="M4 5h16a1 1 0 0 1 1 1v10a1 1 0 0 1-1 1H9l-5 4V6a1 1 0 0 1 1-1z" />
              <line x1="8" y1="10" x2="16" y2="10" />
              <line x1="8" y1="13" x2="13" y2="13" />
            </svg>
          </button>

          <button
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': activeTab === 'bokeh' && drawerExpanded, 'is-selected-tab': activeTab === 'bokeh' }"
            title="Bokeh [B]"
            aria-label="Bokeh"
            @click="onRailTabClick('bokeh')"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <circle cx="9" cy="10" r="4.5" />
              <circle cx="16" cy="14" r="3.5" />
              <circle cx="15" cy="6.5" r="1.8" />
            </svg>
          </button>

          <button
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': activeTab === 'glitter' && drawerExpanded, 'is-selected-tab': activeTab === 'glitter' }"
            title="Glitter [G]"
            aria-label="Glitter"
            @click="onRailTabClick('glitter')"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <path d="M12 3l1.8 5.2L19 10l-5.2 1.8L12 17l-1.8-5.2L5 10l5.2-1.8L12 3z" />
              <path d="M18.5 16l.7 2 2 .7-2 .7-.7 2-.7-2-2-.7 2-.7.7-2z" />
            </svg>
          </button>

          <button
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': activeTab === 'postprocess' && drawerExpanded, 'is-selected-tab': activeTab === 'postprocess' }"
            title="Post-Processing"
            aria-label="Post-Processing"
            @click="onRailTabClick('postprocess')"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <circle cx="12" cy="12" r="4" />
              <line x1="12" y1="2" x2="12" y2="5" />
              <line x1="12" y1="19" x2="12" y2="22" />
              <line x1="4.93" y1="4.93" x2="7.05" y2="7.05" />
              <line x1="16.95" y1="16.95" x2="19.07" y2="19.07" />
              <line x1="2" y1="12" x2="5" y2="12" />
              <line x1="19" y1="12" x2="22" y2="12" />
              <line x1="4.93" y1="19.07" x2="7.05" y2="16.95" />
              <line x1="16.95" y1="7.05" x2="19.07" y2="4.93" />
            </svg>
          </button>

          <button
            v-if="hybridMode"
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': activeTab === 'preview' && drawerExpanded, 'is-selected-tab': activeTab === 'preview' }"
            title="Capture Preview (1:1)"
            aria-label="Capture Preview"
            @click="onRailTabClick('preview')"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <path d="M23 19a2 2 0 0 1-2 2H3a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h4l2-3h6l2 3h4a2 2 0 0 1 2 2z" />
              <circle cx="12" cy="13" r="4" />
            </svg>
          </button>

          <button
            v-if="hybridMode"
            type="button"
            class="dbp-rail-btn dbp-rail-json"
            :class="{ 'is-active': activeTab === 'json' && drawerExpanded, 'is-selected-tab': activeTab === 'json' }"
            title="Raw JSON Editor"
            aria-label="Raw JSON Editor"
            @click="onRailTabClick('json')"
          >
            <span class="dbp-json-glyph">{ }</span>
          </button>
        </div>

        <div class="dbp-rail-footer">
          <button
            v-if="!hybridMode"
            type="button"
            class="dbp-rail-btn"
            :title="dockSide === 'left' ? 'Dock Right' : 'Dock Left'"
            aria-label="Flip Dock Side"
            @click="toggleDockSide"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <polyline points="8 7 4 12 8 17" />
              <polyline points="16 7 20 12 16 17" />
              <line x1="4" y1="12" x2="20" y2="12" />
            </svg>
          </button>

          <button
            type="button"
            class="dbp-rail-btn"
            :class="{ 'is-active': timelineOpen }"
            title="Toggle Bottom Timeline"
            aria-label="Toggle Bottom Timeline"
            @click="timelineOpen = !timelineOpen"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <rect x="3" y="4" width="18" height="16" rx="2" />
              <line x1="3" y1="15" x2="21" y2="15" />
              <line x1="10" y1="15" x2="10" y2="20" />
            </svg>
          </button>

          <button
            type="button"
            class="dbp-rail-btn dbp-rail-close"
            title="Hide All (Alt+B)"
            aria-label="Hide All"
            @click="closePanel"
          >
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
              <line x1="18" y1="6" x2="6" y2="18" />
              <line x1="6" y1="6" x2="18" y2="18" />
            </svg>
          </button>
        </div>
      </nav>

      <section v-show="drawerExpanded" class="dbp-drawer" :style="drawerStyle">
        <header class="dbp-header">
          <div class="dbp-header-top">
            <strong class="dbp-title">{{ tabTitle }}</strong>
            <span v-if="copyStatus" class="dbp-status">{{ copyStatus }}</span>
          </div>
          <div class="dbp-badge" :title="autoMapBadge">{{ autoMapBadge }}</div>
        </header>

        <template v-if="activeTab === 'bones'">
          <div class="dbp-toolbar">
            <div class="dbp-row">
              <button
                type="button"
                class="dbp-btn"
                :class="{ 'is-committed': pickMode }"
                @click="pickMode = !pickMode"
              >
                Show Bones: {{ pickMode ? "ON" : "OFF" }}
              </button>
              <button type="button" class="dbp-btn" @click="scanBones">Re-Scan</button>
              <button type="button" class="dbp-btn" @click="autoMapRoles(true)">Auto-Map</button>
              <button type="button" class="dbp-btn" @click="expandAllBones">Expand All</button>
              <button type="button" class="dbp-btn" @click="collapseAllBones">Collapse All</button>
            </div>
            <slot name="bones-hitbox" />
            <div class="dbp-talk">
              Talk ({{ talkAnims.length }}): {{ talkAnims.join(", ") || "none" }}
            </div>
            <input
              v-model="searchQuery"
              type="text"
              class="dbp-input"
              placeholder="Search bones..."
            />
          </div>
          <div class="dbp-body dbp-body--bones">
            <div ref="listRef" class="dbp-bones-list">
              <div
                v-for="row in filteredBones"
                :key="row.name"
                :data-bone="row.name"
                class="dbp-bone-row"
                :class="{ 'is-selected': selectedBoneName === row.name }"
                :style="{ paddingLeft: `${6 + row.depth * 12}px` }"
                @mouseenter="hoveredBoneName = row.name"
                @mouseleave="hoveredBoneName = ''"
                @click="selectedBoneName = row.name"
              >
                <div class="dbp-bone-left">
                  <button
                    v-if="row.hasChildren"
                    type="button"
                    class="dbp-tree-toggle"
                    @click.stop="toggleBoneCollapse(row.name)"
                  >
                    {{ collapsedBones.has(row.name) ? "▸" : "▾" }}
                  </button>
                  <span v-else class="dbp-tree-spacer" />
                  <span class="dbp-bone-name dbp-mono" :title="row.name">{{ row.name }}</span>
                </div>
                <select
                  :value="roleMap[row.name]"
                  class="dbp-select"
                  @click.stop
                  @change="setBoneRole(row.name, $event.target.value)"
                >
                  <option v-for="r in ROLES" :key="r" :value="r">{{ r }}</option>
                </select>
              </div>
            </div>
          </div>
        </template>

        <template v-else-if="activeTab === 'slots'">
          <div class="dbp-toolbar">
            <div class="dbp-slot-controls">
              <span class="dbp-batch-label">Zoom</span>
              <button type="button" class="dbp-btn" @click="stepCanvasZoom(-0.1)">-</button>
              <input
                type="range"
                min="0.25"
                max="2"
                step="0.05"
                class="dbp-slider"
                :value="canvasZoom"
                @input="setCanvasZoom($event.target.value)"
              />
              <button type="button" class="dbp-btn" @click="stepCanvasZoom(0.1)">+</button>
              <span class="dbp-val dbp-mono">{{ canvasZoom.toFixed(2) }}x</span>
              <button type="button" class="dbp-btn" @click="setCanvasZoom(1)">1.0x</button>
            </div>

            <div class="dbp-row is-nowrap">
              <input
                v-model="newPattern"
                type="text"
                class="dbp-input dbp-flex1"
                placeholder="Pattern (e.g. FX_Light_*)"
                @keydown.enter="addPattern"
              />
              <button type="button" class="dbp-btn" @click="addPattern">+ Add Pattern</button>
            </div>

            <div v-if="wildcardEntries.length" class="dbp-wildcards">
              <div v-for="[pat, raw] in wildcardEntries" :key="pat" class="dbp-slot-controls">
                <span class="dbp-ellipsis dbp-flex1 dbp-mono" :title="pat">{{ pat }}</span>
                <input
                  type="range"
                  min="0"
                  max="1"
                  step="0.01"
                  class="dbp-slider-sm"
                  :value="getOverrideAlpha(raw)"
                  @input="setSlotAlpha(pat, $event.target.value)"
                />
                <span class="dbp-val dbp-mono">{{ getOverrideAlpha(raw).toFixed(2) }}</span>
                <button type="button" class="dbp-btn" @click="setSlotAlpha(pat, 0)">0</button>
                <button type="button" class="dbp-btn dbp-btn-danger" @click="resetSlot(pat)">×</button>
              </div>
            </div>

            <input
              v-model="slotSearch"
              type="text"
              class="dbp-input"
              placeholder="Search slots / meshes..."
            />

            <div class="dbp-row">
              <div class="dbp-seg">
                <button
                  v-for="[key, label] in [['all', 'All'], ['mesh', 'Mesh'], ['fx', 'FX_*'], ['overridden', 'Overridden']]"
                  :key="key"
                  type="button"
                  class="dbp-seg-btn"
                  :class="{ 'is-active': slotFilter === key }"
                  @click="slotFilter = key"
                >
                  {{ label }}
                </button>
              </div>
              <button type="button" class="dbp-btn" @click="selectVisibleSlots">Select Vis</button>
              <button type="button" class="dbp-btn" @click="clearSelectedSlots">
                Clear ({{ selectedSlots.size }})
              </button>
            </div>

            <div v-if="selectedSlots.size > 0" class="dbp-batch">
              <div class="dbp-slot-controls">
                <span class="dbp-batch-label">Sel: {{ selectedSlots.size }}</span>
                <input
                  type="range"
                  min="0"
                  max="1"
                  step="0.01"
                  class="dbp-slider"
                  :value="batchAlpha"
                  @input="applyBatchAlpha($event.target.value)"
                />
                <span class="dbp-val dbp-mono">{{ Number(batchAlpha).toFixed(2) }}</span>
                <button type="button" class="dbp-btn" @click="applyBatchAlpha(0)">0</button>
                <button type="button" class="dbp-btn" @click="resetBatchSlots">Reset</button>
                <button type="button" class="dbp-btn is-committed" @click="commitBatchOverrides">+Ov</button>
              </div>
            </div>
          </div>

          <div class="dbp-body">
            <div
              v-for="(s, idx) in filteredSlots"
              :key="s.index"
              class="dbp-slot-item"
              :class="{ 'is-overridden': isSlotOverridden(s.name), 'is-checked': selectedSlots.has(s.name) }"
              @mouseenter="hoveredSlotName = s.name"
              @mouseleave="hoveredSlotName === s.name && (hoveredSlotName = '')"
            >
              <div class="dbp-slot-head">
                <div class="dbp-slot-left">
                  <input
                    type="checkbox"
                    class="dbp-check"
                    :checked="selectedSlots.has(s.name)"
                    @click="toggleSlotSelect(s.name, idx, $event)"
                  />
                  <span class="dbp-ellipsis dbp-mono" :title="s.name">{{ s.name }}</span>
                </div>
                <span class="dbp-slot-meta dbp-mono" :title="s.attachmentName">
                  [{{ s.attachmentType }}] {{ s.attachmentName || "-" }}
                </span>
              </div>
              <div class="dbp-slot-controls">
                <input
                  type="range"
                  min="0"
                  max="1"
                  step="0.01"
                  class="dbp-slider"
                  :value="getSlotEffectiveAlpha(s.name)"
                  @input="setSlotAlpha(s.name, $event.target.value)"
                />
                <span class="dbp-val dbp-mono">{{ getSlotEffectiveAlpha(s.name).toFixed(2) }}</span>
                <button type="button" class="dbp-btn" @click="setSlotAlpha(s.name, 0)">0</button>
                <button type="button" class="dbp-btn" @click="resetSlot(s.name)">Reset</button>
                <button
                  type="button"
                  class="dbp-btn"
                  :class="{ 'is-committed': s.name in slotOverrides }"
                  :title="s.name in slotOverrides ? 'Remove override' : 'Commit override'"
                  @click="toggleCommitOverride(s.name)"
                >
                  {{ s.name in slotOverrides ? "✓Ov" : "+Ov" }}
                </button>
              </div>
            </div>
          </div>
        </template>

        <template v-else-if="activeTab === 'anims'">
          <div class="dbp-toolbar">
            <input
              v-model="animSearch"
              type="text"
              class="dbp-input"
              placeholder="Search animations..."
            />
            <div class="dbp-row dbp-row-between">
              <div class="dbp-seg">
                <button
                  v-for="[key, label] in [['all', 'All'], ['unmapped', 'Unmapped'], ['mapped', 'Mapped']]"
                  :key="key"
                  type="button"
                  class="dbp-seg-btn"
                  :class="{ 'is-active': animFilter === key }"
                  @click="animFilter = key"
                >
                  {{ label }}
                </button>
              </div>
              <span class="dbp-slot-meta dbp-mono">
                {{ filteredAnims.length }} / {{ animItems.length }}
              </span>
            </div>
          </div>

          <div class="dbp-body">
            <div v-for="item in filteredAnims" :key="item.name" class="dbp-anim-row">
              <button type="button" class="dbp-btn dbp-btn-play" @click="playAnimRow(item.name)">▶</button>
              <span
                class="dbp-ellipsis dbp-flex1 dbp-anim-name dbp-mono"
                :title="`Copy ${item.name}`"
                @click="copyText(item.name)"
              >
                {{ item.name }}
              </span>
              <span class="dbp-anim-dur dbp-mono">{{ item.duration.toFixed(2) }}s</span>
              <span
                class="dbp-tag"
                :class="item.mapped ? 'dbp-tag-mapped' : 'dbp-tag-unmapped'"
              >
                {{ item.mapped ? "Mapped" : "Unmapped" }}
              </span>
            </div>
          </div>
        </template>

        <template v-else-if="activeTab === 'playrule'">
          <div class="dbp-body">
            <div v-if="startIdleFadeRows.length" class="dbp-rule-group">
              <div class="dbp-rule-header">
                <span>Start / Idle Fade</span>
              </div>
              <div v-for="row in startIdleFadeRows" :key="row.id" class="dbp-fade-item">
                <div class="dbp-fade-head">
                  <label class="dbp-fade-toggle">
                    <input
                      type="checkbox"
                      class="dbp-check"
                      :checked="Boolean(row.entry.effect?.[row.effectKey])"
                      @change="toggleFadeEffect(row.entry, row.effectKey, $event.target.checked)"
                    />
                    <span class="dbp-ellipsis">{{ row.label }}</span>
                    <span class="dbp-anim-dur dbp-mono">({{ row.entry.name }})</span>
                  </label>
                </div>
                <div v-if="row.entry.effect?.[row.effectKey]" class="dbp-fade-controls">
                  <span class="dbp-slot-label">delay</span>
                  <input
                    type="number"
                    min="0"
                    step="0.05"
                    class="dbp-input dbp-fade-num dbp-mono"
                    :value="row.entry.effect[row.effectKey].delay ?? 0"
                    @input="updateFadeEffectField(row.entry, row.effectKey, 'delay', $event.target.value)"
                  />
                  <span class="dbp-slot-label">dur</span>
                  <input
                    type="number"
                    min="0"
                    step="0.05"
                    class="dbp-input dbp-fade-num dbp-mono"
                    :value="row.entry.effect[row.effectKey].duration ?? 0.2"
                    @input="updateFadeEffectField(row.entry, row.effectKey, 'duration', $event.target.value)"
                  />
                  <input
                    type="color"
                    class="dbp-color-swatch"
                    :value="/^#[0-9a-f]{6}$/i.test(row.entry.effect[row.effectKey].color || '') ? row.entry.effect[row.effectKey].color : '#FFFFFF'"
                    @input="updateFadeEffectColor(row.entry, row.effectKey, $event.target.value)"
                  />
                  <input
                    type="text"
                    maxlength="9"
                    class="dbp-input dbp-fade-hex dbp-mono"
                    placeholder="#FFFFFF"
                    :value="row.entry.effect[row.effectKey].color ?? '#FFFFFF'"
                    @input="updateFadeEffectColor(row.entry, row.effectKey, $event.target.value, false)"
                    @blur="updateFadeEffectColor(row.entry, row.effectKey, $event.target.value, true)"
                  />
                </div>
              </div>
            </div>

            <div v-for="group in interactiveRuleGroups" :key="group.id" class="dbp-rule-group">
              <div class="dbp-rule-header">
                <span>{{ group.header }}</span>
                <button
                  v-if="group.pairs.length"
                  type="button"
                  class="dbp-btn"
                  @click="swapGroupAMPairs(group)"
                >
                  Swap _A ↔ _M
                </button>
              </div>
              <div
                v-for="(entry, idx) in group.entries"
                :key="`${group.id}:${entry.name}:${idx}`"
                class="dbp-anim-row"
              >
                <span class="dbp-ellipsis dbp-flex1 dbp-mono" :title="entry.name">{{ entry.name }}</span>
                <span class="dbp-slot-label">slot</span>
                <input
                  type="number"
                  min="0"
                  step="1"
                  class="dbp-input dbp-slot-input dbp-mono"
                  :value="entry.slot ?? 0"
                  @input="updateRuleEntrySlot(entry, $event.target.value)"
                />
              </div>
            </div>
          </div>
        </template>

        <template v-else-if="activeTab === 'subtitles'">
          <div class="dbp-toolbar">
            <div class="dbp-row">
              <button
                type="button"
                class="dbp-btn"
                :class="{ 'is-active': subPinned }"
                @click="toggleSubPin"
              >
                Pin: {{ subPinned ? "ON" : "OFF" }}
              </button>
              <button type="button" class="dbp-btn" @click="addSubLine">+ Add Line</button>
            </div>
          </div>

          <div class="dbp-body">
            <div v-for="(entry, idx) in subEntries" :key="idx" class="dbp-sub-item">
              <div class="dbp-slot-controls">
                <button type="button" class="dbp-btn dbp-btn-play" @click="previewSubRow(idx, true)">▶</button>
                <input
                  v-model="entry.anim"
                  type="text"
                  class="dbp-input dbp-sub-anim dbp-mono"
                  placeholder="Talk_01"
                />
                <input
                  v-model="entry.file"
                  type="text"
                  class="dbp-input dbp-flex1 dbp-mono"
                  placeholder="chXXXX_memoriallobby_1_1.ogg"
                />
                <label class="dbp-sub-append" title="Append to previous line">
                  <input
                    v-model="entry.append"
                    type="checkbox"
                    class="dbp-check"
                    @change="previewSubRow(idx, false)"
                  />
                  +
                </label>
              </div>
              <textarea
                v-model="entry.subtitle"
                rows="2"
                class="dbp-input dbp-sub-textarea"
                placeholder="Subtitle text..."
                @input="previewSubRow(idx, false)"
              ></textarea>
            </div>
          </div>
        </template>

        <div id="dbp-bokeh-mount" v-show="activeTab === 'bokeh'" class="dbp-body dbp-fx-mount">
          <slot name="tab-bokeh" />
        </div>
        <div id="dbp-glitter-mount" v-show="activeTab === 'glitter'" class="dbp-body dbp-fx-mount">
          <slot name="tab-glitter" />
        </div>
        <slot v-if="activeTab === 'preview'" name="tab-preview" />
        <slot v-if="activeTab === 'json'" name="tab-json" />

        <div v-if="activeTab === 'postprocess'" class="dbp-body" style="padding: 12px; display: flex; flex-direction: column; gap: 10px; overflow-y: auto;">
          <label
            style="display: flex; align-items: center; justify-content: space-between; padding: 8px 10px; border-radius: 6px; background: rgba(255,255,255,0.06); cursor: pointer;"
          >
            <div style="display: flex; align-items: center; gap: 6px;">
              <strong style="font-size: 13px;">Post-Processing (Master)</strong>
              <span
                v-if="ppLoaded"
                style="font-size: 10px; padding: 1px 5px; border-radius: 4px; background: rgba(255,255,255,0.1); opacity: 0.85;"
                :title="ppState.hdrActive ? 'WebGL2 RGBA16F HDR FBO active' : 'Fallback RGBA8 FBO'"
              >{{ ppState.hdrActive ? 'HDR 16F' : '8-bit' }}</span>
            </div>
            <input
              type="checkbox"
              class="dbp-check"
              :checked="ppState.enabled"
              @change="updatePpKey('enabled', $event.target.checked)"
            />
          </label>

          <label
            style="display: flex; align-items: center; justify-content: space-between; padding: 7px 10px; border-radius: 6px; background: rgba(255,255,255,0.04); cursor: pointer;"
            title="Decode sRGB to Linear before post-process color math, then encode back to sRGB before IGN dithering"
          >
            <span style="font-size: 12px;">Linear Color Space (A/B)</span>
            <input
              type="checkbox"
              class="dbp-check"
              :checked="ppState.linearColorSpace"
              @change="updatePpKey('linearColorSpace', $event.target.checked)"
            />
          </label>

          <label
            style="display: flex; align-items: center; justify-content: space-between; padding: 7px 10px; border-radius: 6px; background: rgba(255,255,255,0.04); cursor: pointer;"
            title="Use WebGL2 RGBA16F HDR FBO (smoother multi-layer blend, heavier on iGPU fill-rate)"
          >
            <span style="font-size: 12px;">HDR 16F Buffer (A/B)</span>
            <input
              type="checkbox"
              class="dbp-check"
              :checked="ppState.hdrBuffer"
              @change="updatePpKey('hdrBuffer', $event.target.checked)"
            />
          </label>

          <div
            :style="{
              display: 'flex',
              flexDirection: 'column',
              gap: '8px',
              opacity: ppState.enabled ? 1 : 0.45,
              transition: 'opacity 0.15s ease',
            }"
          >
            <div style="display: flex; gap: 6px;">
              <button type="button" class="dbp-btn dbp-flex1" @click="setAllPpEffects(true)">All ON</button>
              <button type="button" class="dbp-btn dbp-flex1" @click="setAllPpEffects(false)">All OFF</button>
              <button type="button" class="dbp-btn dbp-flex1" @click="resetPpEffects">Toggles</button>
            </div>

            <div style="display: flex; flex-direction: column; gap: 6px; padding: 8px 10px; border-radius: 6px; background: rgba(255,255,255,0.03);">
              <label style="display: flex; align-items: center; justify-content: space-between; cursor: pointer;">
                <strong style="font-family: var(--font-display, 'Outfit', sans-serif); font-size: 12px;">Color Adjustments</strong>
                <input type="checkbox" class="dbp-check" :checked="ppState.colorAdjustments" @change="updatePpKey('colorAdjustments', $event.target.checked)" />
              </label>
              <template v-if="ppLoaded">
                <label style="display: grid; grid-template-columns: 78px 1fr 64px; align-items: center; gap: 6px; font-size: 11px;">
                  <span>Exposure</span>
                  <input type="range" class="dbp-slider" min="-3" max="5" step="0.05" :value="ppParams.postExposure" @input="updatePpNum('postExposure', $event.target.value)" />
                  <input type="number" step="0.05" class="dbp-input dbp-mono" style="padding: 2px 4px;" :value="ppParams.postExposure" @input="updatePpNum('postExposure', $event.target.value)" />
                </label>
                <label style="display: grid; grid-template-columns: 78px 1fr 64px; align-items: center; gap: 6px; font-size: 11px;">
                  <span>Contrast</span>
                  <input type="range" class="dbp-slider" min="-100" max="100" step="1" :value="ppParams.contrast" @input="updatePpNum('contrast', $event.target.value)" />
                  <input type="number" step="1" class="dbp-input dbp-mono" style="padding: 2px 4px;" :value="ppParams.contrast" @input="updatePpNum('contrast', $event.target.value)" />
                </label>
                <label style="display: grid; grid-template-columns: 78px 1fr 64px; align-items: center; gap: 6px; font-size: 11px;">
                  <span>Saturation</span>
                  <input type="range" class="dbp-slider" min="-100" max="100" step="1" :value="ppParams.saturation" @input="updatePpNum('saturation', $event.target.value)" />
                  <input type="number" step="1" class="dbp-input dbp-mono" style="padding: 2px 4px;" :value="ppParams.saturation" @input="updatePpNum('saturation', $event.target.value)" />
                </label>
                <div style="display: flex; flex-direction: column; gap: 4px; margin-top: 2px;">
                  <span style="font-size: 11px; opacity: 0.75;">Filter RGB</span>
                  <label v-for="ch in ['r', 'g', 'b']" :key="ch" style="display: grid; grid-template-columns: 24px 1fr 64px; align-items: center; gap: 6px; font-size: 11px;">
                    <span style="text-transform: uppercase; opacity: 0.85;">{{ ch }}</span>
                    <input type="range" class="dbp-slider" min="0" max="2" step="0.01" :value="ppParams.colorFilter[ch]" @input="updatePpVec('colorFilter', ch, $event.target.value)" />
                    <input type="number" step="0.01" min="0" max="2" class="dbp-input dbp-mono" style="padding: 2px 4px;" :value="ppParams.colorFilter[ch]" @input="updatePpVec('colorFilter', ch, $event.target.value)" />
                  </label>
                </div>
              </template>
            </div>

            <div style="display: flex; flex-direction: column; gap: 8px; padding: 8px 10px; border-radius: 6px; background: rgba(255,255,255,0.03);">
              <label style="display: flex; align-items: center; justify-content: space-between; cursor: pointer;">
                <strong style="font-family: var(--font-display, 'Outfit', sans-serif); font-size: 12px;">Lift / Gamma / Gain</strong>
                <input type="checkbox" class="dbp-check" :checked="ppState.liftGammaGain" @change="updatePpKey('liftGammaGain', $event.target.checked)" />
              </label>
              <template v-if="ppLoaded">
                <div v-for="vec in ['lift', 'gamma', 'gain']" :key="vec" style="display: flex; flex-direction: column; gap: 4px; padding-top: 4px; border-top: 1px solid rgba(255,255,255,0.06);">
                  <span style="font-size: 11px; font-weight: 600; text-transform: capitalize; opacity: 0.9;">{{ vec }}</span>
                  <label
                    v-for="ch in ['x', 'y', 'z', 'w']"
                    :key="ch"
                    style="display: grid; grid-template-columns: 24px 1fr 68px; align-items: center; gap: 6px; font-size: 11px;"
                  >
                    <span style="text-transform: uppercase; opacity: 0.8;" :title="ch === 'w' ? 'Master (W)' : ch.toUpperCase()">{{ ch === 'x' ? 'R' : ch === 'y' ? 'G' : ch === 'z' ? 'B' : 'W' }}</span>
                    <input
                      type="range"
                      class="dbp-slider"
                      :min="ch === 'w' ? -1 : 0"
                      :max="ch === 'w' ? 1 : 2"
                      step="0.01"
                      :value="ppParams[vec][ch]"
                      @input="updatePpVec(vec, ch, $event.target.value)"
                    />
                    <input
                      type="number"
                      step="0.01"
                      class="dbp-input dbp-mono"
                      style="padding: 2px 4px;"
                      :value="ppParams[vec][ch]"
                      @input="updatePpVec(vec, ch, $event.target.value)"
                    />
                  </label>
                </div>
              </template>
            </div>

            <div style="display: flex; flex-direction: column; gap: 6px; padding: 8px 10px; border-radius: 6px; background: rgba(255,255,255,0.03);">
              <label style="display: flex; align-items: center; justify-content: space-between; cursor: pointer;">
                <strong style="font-family: var(--font-display, 'Outfit', sans-serif); font-size: 12px;">Chromatic Aberration</strong>
                <input type="checkbox" class="dbp-check" :checked="ppState.chromaticAberration" @change="updatePpKey('chromaticAberration', $event.target.checked)" />
              </label>
              <label v-if="ppLoaded" style="display: grid; grid-template-columns: 78px 1fr 64px; align-items: center; gap: 6px; font-size: 11px;">
                <span>Intensity</span>
                <input type="range" class="dbp-slider" min="0" max="1" step="0.01" :value="ppParams.caIntensity" @input="updatePpNum('caIntensity', $event.target.value)" />
                <input type="number" step="0.01" min="0" max="1" class="dbp-input dbp-mono" style="padding: 2px 4px;" :value="ppParams.caIntensity" @input="updatePpNum('caIntensity', $event.target.value)" />
              </label>
            </div>

            <div style="display: flex; flex-direction: column; gap: 6px; padding: 8px 10px; border-radius: 6px; background: rgba(255,255,255,0.03);">
              <label style="display: flex; align-items: center; justify-content: space-between; cursor: pointer;">
                <strong style="font-family: var(--font-display, 'Outfit', sans-serif); font-size: 12px;">Depth of Field</strong>
                <input type="checkbox" class="dbp-check" :checked="ppState.depthOfField" @change="updatePpKey('depthOfField', $event.target.checked)" />
              </label>
              <label v-if="ppLoaded" style="display: grid; grid-template-columns: 78px 1fr 64px; align-items: center; gap: 6px; font-size: 11px;">
                <span>Max Radius</span>
                <input type="range" class="dbp-slider" min="0" max="6" step="0.05" :value="ppParams.dofRadius" @input="updatePpNum('dofRadius', $event.target.value)" />
                <input type="number" step="0.05" min="0" class="dbp-input dbp-mono" style="padding: 2px 4px;" :value="ppParams.dofRadius" @input="updatePpNum('dofRadius', $event.target.value)" />
              </label>
            </div>

            <div style="display: flex; flex-direction: column; gap: 6px; padding: 8px 10px; border-radius: 6px; background: rgba(255,255,255,0.03);">
              <label style="display: flex; align-items: center; justify-content: space-between; cursor: pointer;">
                <strong style="font-family: var(--font-display, 'Outfit', sans-serif); font-size: 12px;">Panini Projection</strong>
                <input type="checkbox" class="dbp-check" :checked="ppState.paniniProjection" @change="updatePpKey('paniniProjection', $event.target.checked)" />
              </label>
              <template v-if="ppLoaded">
                <label style="display: grid; grid-template-columns: 78px 1fr 64px; align-items: center; gap: 6px; font-size: 11px;">
                  <span>Distance</span>
                  <input type="range" class="dbp-slider" min="0" max="1" step="0.01" :value="ppParams.paniniDistance" @input="updatePpNum('paniniDistance', $event.target.value)" />
                  <input type="number" step="0.01" min="0" max="1" class="dbp-input dbp-mono" style="padding: 2px 4px;" :value="ppParams.paniniDistance" @input="updatePpNum('paniniDistance', $event.target.value)" />
                </label>
                <label style="display: grid; grid-template-columns: 78px 1fr 64px; align-items: center; gap: 6px; font-size: 11px;">
                  <span>CropToFit</span>
                  <input type="range" class="dbp-slider" min="0" max="1" step="0.01" :value="ppParams.paniniCrop" @input="updatePpNum('paniniCrop', $event.target.value)" />
                  <input type="number" step="0.01" min="0" max="1" class="dbp-input dbp-mono" style="padding: 2px 4px;" :value="ppParams.paniniCrop" @input="updatePpNum('paniniCrop', $event.target.value)" />
                </label>
              </template>
            </div>

            <div v-if="!ppLoaded" style="font-size: 11px; opacity: 0.65; text-align: center; padding: 6px 0;">
              No effects JSON config loaded yet.
            </div>
          </div>

          <div style="display: flex; gap: 8px; margin-top: 4px;">
            <button type="button" class="dbp-btn dbp-flex1" :disabled="!ppLoaded" @click="resetPpParams">Reset Values</button>
            <button type="button" class="dbp-btn dbp-btn-primary dbp-flex1" :disabled="!ppLoaded" @click="savePpJsonFiles">Save JSON</button>
          </div>
        </div>

        <footer v-if="activeTab !== 'bokeh' && activeTab !== 'glitter' && activeTab !== 'postprocess' && activeTab !== 'preview' && activeTab !== 'json'" class="dbp-footer">
          <template v-if="activeTab === 'bones' || activeTab === 'slots'">
            <button type="button" class="dbp-btn" @click="copyInfoJson">Copy info.json</button>
            <button type="button" class="dbp-btn dbp-btn-primary" @click="saveInfoJson">Save info.json</button>
          </template>
          <template v-else-if="activeTab === 'playrule'">
            <button
              type="button"
              class="dbp-btn"
              :disabled="!totalAMPairs"
              @click="swapAllAMPairs"
            >
              Swap All
            </button>
            <button type="button" class="dbp-btn dbp-btn-primary" @click="savePlayRuleJson">Save playRule.json</button>
          </template>
          <template v-else-if="activeTab === 'subtitles'">
            <button type="button" class="dbp-btn" @click="copySubtitlesJson">Copy subtitles.json</button>
            <button type="button" class="dbp-btn dbp-btn-primary" @click="saveSubtitlesJson">Save subtitles.json</button>
          </template>
          <template v-else>
            <button type="button" class="dbp-btn" @click="resetIdleAnim">Reset Idle</button>
            <button type="button" class="dbp-btn" @click="clearTrackOne">Clear T1</button>
          </template>
        </footer>

        <div
          class="dbp-resize-handle"
          title="Drag to resize"
          @pointerdown="onDrawerResizeDown"
        />
      </section>
    </aside>

    <div v-if="isOpen && timelineOpen" ref="timelineRef" class="dbp-timeline" :style="timelineStyle">
      <div class="dbp-tl-top">
        <div class="dbp-seg">
          <button
            type="button"
            class="dbp-seg-btn"
            :class="{ 'is-active': activeTrack === 0 }"
            @click="activeTrack = 0"
          >
            T0
          </button>
          <button
            type="button"
            class="dbp-seg-btn"
            :class="{ 'is-active': activeTrack === 1 }"
            @click="activeTrack = 1"
          >
            T1
          </button>
        </div>

        <button type="button" class="dbp-btn" @click="clearTrackOne">Clear T1</button>
        <button type="button" class="dbp-btn" @click="resetIdleAnim">Reset Idle</button>
        <button
          type="button"
          class="dbp-btn"
          :class="{ 'is-active': animLoop }"
          @click="animLoop = !animLoop"
        >
          Loop: {{ animLoop ? "ON" : "OFF" }}
        </button>
        <button
          type="button"
          class="dbp-btn"
          :class="{ 'is-active': pureMode }"
          @click="togglePureMode"
        >
          Isolate: {{ pureMode ? "ON" : "OFF" }}
        </button>

        <span class="dbp-tl-track dbp-ellipsis dbp-mono" :title="trackState.name || 'No track active'">
          T{{ activeTrack }}: {{ trackState.name || "—" }}
        </span>

        <button
          type="button"
          class="dbp-btn dbp-btn-danger"
          title="Collapse Timeline"
          @click="timelineOpen = false"
        >
          ▾
        </button>
      </div>

      <div class="dbp-tl-scrub">
        <button
          type="button"
          class="dbp-btn dbp-btn-play"
          :disabled="!trackState.name"
          :title="trackState.paused ? 'Play' : 'Pause'"
          @click="toggleTrackPause"
        >
          {{ trackState.paused ? "▶" : "⏸" }}
        </button>
        <button
          type="button"
          class="dbp-btn dbp-mono"
          :disabled="!trackState.duration"
          @click="stepTrackTime(-0.05)"
        >
          -0.05s
        </button>
        <button
          type="button"
          class="dbp-btn dbp-mono"
          :disabled="!trackState.duration"
          @click="stepTrackTime(-1 / 60)"
        >
          -1f
        </button>
        <button
          type="button"
          class="dbp-btn dbp-mono"
          :disabled="!trackState.duration"
          @click="stepTrackTime(1 / 60)"
        >
          +1f
        </button>
        <button
          type="button"
          class="dbp-btn dbp-mono"
          :disabled="!trackState.duration"
          @click="stepTrackTime(0.05)"
        >
          +0.05s
        </button>

        <div class="dbp-tl-track-wrap">
          <div v-if="introCutMarkers.length" class="dbp-tl-markers">
            <button
              v-for="m in introCutMarkers"
              :key="m.label"
              type="button"
              class="dbp-tl-marker dbp-mono"
              :style="{ left: `${(m.time / trackState.duration) * 100}%` }"
              :title="m.title"
              @click="onScrubInput(m.time)"
            >
              {{ m.label }}
            </button>
          </div>
          <input
            type="range"
            class="dbp-slider dbp-tl-slider"
            min="0"
            :max="trackState.duration || 0"
            step="0.001"
            :disabled="!trackState.duration"
            :value="trackState.time"
            @input="onScrubInput($event.target.value)"
          />
        </div>

        <div class="dbp-tl-time">
          <input
            v-model="manualTimeInput"
            type="number"
            step="0.001"
            min="0"
            :max="trackState.duration || 0"
            :disabled="!trackState.duration"
            class="dbp-input dbp-tl-num dbp-mono"
            @focus="onManualTimeFocus"
            @blur="commitManualTime"
            @change="commitManualTime"
            @keydown.enter.prevent="commitManualTime(); $event.target.blur()"
          />
          <span class="dbp-tl-dur dbp-mono">/ {{ trackState.duration.toFixed(3) }}s</span>
        </div>

        <button
          type="button"
          class="dbp-btn"
          :disabled="!trackState.name"
          @click="copyText(trackState.time.toFixed(3))"
        >
          Copy Time
        </button>
      </div>
    </div>

    <button
      v-else-if="isOpen && !timelineOpen"
      type="button"
      class="dbp-tl-pill"
      :style="dockSide === 'left' ? { left: `${sideOffsetPx + 10}px` } : { right: `${sideOffsetPx + 10}px` }"
      title="Expand Bottom Timeline"
      @click="timelineOpen = true"
    >
      ▲ Timeline
    </button>
  </template>
</template>

<style scoped>
.dbp-overlay {
  position: fixed;
  inset: 0;
  z-index: 9998;
}

.dbp-pill {
  position: fixed;
  top: 10px;
  left: 10px;
  z-index: 9999;
  background: rgba(var(--st-panel-rgb, 15, 22, 34), 0.88);
  backdrop-filter: blur(12px);
  border: 1px solid rgba(148, 163, 184, 0.22);
  color: #e2e8f0;
  font: 500 11px/1.2 var(--font-body, "IBM Plex Sans", "Segoe UI", system-ui, sans-serif);
  padding: 6px 12px;
  border-radius: 999px;
  cursor: pointer;
  transition: border-color 150ms ease, background-color 150ms ease;
}

.dbp-pill:hover {
  border-color: var(--st-accent, #128afa);
  background: rgba(var(--st-accent-rgb, 18, 138, 250), 0.16);
}

.dbp-dock {
  position: fixed;
  top: 0;
  bottom: 0;
  z-index: 9999;
  display: flex;
  flex-direction: row;
  font: 400 11px/1.35 var(--font-body, "IBM Plex Sans", "Segoe UI", system-ui, sans-serif);
  color: #e2e8f0;
  pointer-events: none;
}

.dbp-dock.is-left {
  left: 0;
}

.dbp-dock.is-right {
  right: 0;
  flex-direction: row-reverse;
}

.dbp-dock > * {
  pointer-events: auto;
}

.dbp-rail {
  width: 44px;
  height: 100%;
  flex-shrink: 0;
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  align-items: center;
  padding: 8px 0;
  box-sizing: border-box;
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.94);
  backdrop-filter: blur(12px);
  border-right: 1px solid rgba(148, 163, 184, 0.16);
}

.dbp-dock.is-right .dbp-rail {
  border-right: none;
  border-left: 1px solid rgba(148, 163, 184, 0.16);
}

.dbp-rail-tabs,
.dbp-rail-footer {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 6px;
  width: 100%;
}

.dbp-rail-btn {
  position: relative;
  width: 34px;
  height: 34px;
  display: flex;
  align-items: center;
  justify-content: center;
  border: 1px solid transparent;
  border-radius: 6px;
  background: transparent;
  color: #94a3b8;
  cursor: pointer;
  padding: 0;
  transition: color 150ms ease, background-color 150ms ease, border-color 150ms ease;
}

.dbp-rail-btn svg {
  width: 16px;
  height: 16px;
}

.dbp-rail-btn:hover {
  color: #f1f5f9;
  background: rgba(148, 163, 184, 0.12);
}

.dbp-rail-btn.is-selected-tab {
  color: #cbd5e1;
  background: rgba(148, 163, 184, 0.08);
}

.dbp-rail-btn.is-active {
  color: #ffffff;
  background: rgba(var(--st-accent-rgb, 18, 138, 250), 0.22);
  border-color: rgba(var(--st-accent-rgb, 18, 138, 250), 0.45);
}

.dbp-rail-btn.is-active::before {
  content: "";
  position: absolute;
  left: -5px;
  top: 6px;
  bottom: 6px;
  width: 3px;
  border-radius: 2px;
  background: var(--st-accent, #128afa);
}

.dbp-dock.is-right .dbp-rail-btn.is-active::before {
  left: auto;
  right: -5px;
}

.dbp-rail-close:hover {
  color: #fca5a5;
  background: rgba(239, 68, 68, 0.18);
  border-color: rgba(239, 68, 68, 0.35);
}

.dbp-bone-left {
  display: flex;
  align-items: center;
  gap: 4px;
  min-width: 0;
  flex: 1;
}

.dbp-tree-toggle {
  width: 14px;
  height: 16px;
  padding: 0;
  border: none;
  border-radius: 3px;
  background: transparent;
  color: #94a3b8;
  font-size: 10px;
  line-height: 1;
  cursor: pointer;
  flex-shrink: 0;
  display: inline-flex;
  align-items: center;
  justify-content: center;
}

.dbp-tree-toggle:hover {
  color: #f1f5f9;
  background: rgba(148, 163, 184, 0.16);
}

.dbp-tree-spacer {
  width: 14px;
  flex-shrink: 0;
}

.dbp-fx-mount {
  padding: 8px 10px;
}

.dbp-body--bones {
  display: flex;
  flex-direction: column;
  overflow: hidden;
  min-height: 0;
  min-width: 0;
  padding: 0;
}

.dbp-bones-list {
  flex: 1;
  min-height: 0;
  min-width: 0;
  width: 100%;
  max-width: 100%;
  overflow: auto;
  padding: 8px 12px;
  box-sizing: border-box;
  display: flex;
  flex-direction: column;
  gap: 4px;
}

.dbp-bones-list::-webkit-scrollbar {
  width: 6px;
  height: 6px;
}

.dbp-bones-list::-webkit-scrollbar-track {
  background: transparent;
}

.dbp-bones-list::-webkit-scrollbar-thumb {
  background: rgba(148, 163, 184, 0.28);
  border-radius: 3px;
}

.dbp-bones-list::-webkit-scrollbar-thumb:hover {
  background: rgba(148, 163, 184, 0.45);
}

.dbp-bones-list::-webkit-scrollbar-corner {
  background: transparent;
}

.dbp-bones-list .dbp-bone-row {
  width: max-content;
  min-width: 100%;
  display: flex;
  align-items: center;
  box-sizing: border-box;
}

.dbp-bones-list .dbp-bone-left {
  flex: 1 0 auto;
  min-width: auto;
}

.dbp-bone-name {
  white-space: nowrap;
  overflow: visible;
  text-overflow: clip;
  flex-shrink: 0;
}

.dbp-bones-list .dbp-select {
  position: sticky;
  right: 0;
  margin-left: auto;
  flex-shrink: 0;
  z-index: 1;
  background: var(--st-panel, #0f1622);
  box-shadow: -8px 0 8px -4px rgba(var(--st-panel-rgb, 15, 22, 34), 0.95);
}

.dbp-drawer {
  position: relative;
  height: 100%;
  min-width: 280px;
  max-width: min(680px, 80vw);
  display: flex;
  flex-direction: column;
  overflow: hidden;
  box-sizing: border-box;
  background: rgba(var(--st-panel-rgb, 15, 22, 34), 0.88);
  backdrop-filter: blur(12px);
  border-right: 1px solid rgba(148, 163, 184, 0.16);
  transition: width 150ms ease;
}

.dbp-dock.is-right .dbp-drawer {
  border-right: none;
  border-left: 1px solid rgba(148, 163, 184, 0.16);
}

.dbp-dock.is-resizing .dbp-drawer,
.dbp-dock.is-resizing ~ .dbp-timeline {
  transition: none;
}

.dbp-resize-handle {
  position: absolute;
  top: 0;
  bottom: 0;
  right: -3px;
  width: 6px;
  cursor: ew-resize;
  z-index: 4;
  touch-action: none;
}

.dbp-dock.is-right .dbp-resize-handle {
  right: auto;
  left: -3px;
}

.dbp-resize-handle:hover,
.dbp-dock.is-resizing .dbp-resize-handle {
  background: rgba(var(--st-accent-rgb, 18, 138, 250), 0.45);
}

.dbp-ghost-splitter {
  position: fixed;
  bottom: 0;
  width: 2px;
  background: var(--st-accent, #128afa);
  box-shadow: 0 0 8px rgba(var(--st-accent-rgb, 18, 138, 250), 0.85);
  z-index: 10005;
  pointer-events: none;
}

.dbp-json-glyph {
  font: 700 11px/1 ui-monospace, SFMono-Regular, Consolas, monospace;
  letter-spacing: -0.05em;
}

.dbp-header {
  flex-shrink: 0;
  padding: 10px 12px 8px;
  border-bottom: 1px solid rgba(148, 163, 184, 0.16);
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.45);
}

.dbp-header-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  min-height: 20px;
}

.dbp-title {
  font-family: var(--font-display, "Outfit", "Segoe UI", sans-serif);
  font-size: 13px;
  font-weight: 600;
  letter-spacing: 0.01em;
  color: #f8fafc;
}

.dbp-status {
  padding: 2px 7px;
  border-radius: 999px;
  background: rgba(16, 185, 129, 0.18);
  border: 1px solid rgba(16, 185, 129, 0.4);
  color: #6ee7b7;
  font: 500 10px/1.2 var(--font-body, "IBM Plex Sans", "Segoe UI", system-ui, sans-serif);
}

.dbp-badge {
  margin-top: 4px;
  font: 400 10px/1.3 ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  color: #94a3b8;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.dbp-toolbar {
  flex-shrink: 0;
  display: flex;
  flex-direction: column;
  gap: 6px;
  padding: 8px 12px;
  border-bottom: 1px solid rgba(148, 163, 184, 0.12);
}

.dbp-body {
  flex: 1;
  min-height: 0;
  overflow-y: auto;
  overflow-x: hidden;
  padding: 8px 12px;
  display: flex;
  flex-direction: column;
  gap: 6px;
  scrollbar-width: thin;
  scrollbar-color: rgba(var(--st-accent-rgb, 18, 138, 250), 0.34) transparent;
}

.dbp-body::-webkit-scrollbar {
  width: 6px;
  height: 6px;
}

.dbp-body::-webkit-scrollbar-track {
  background: transparent;
}

.dbp-body::-webkit-scrollbar-thumb {
  background: rgba(var(--st-accent-rgb, 18, 138, 250), 0.34);
  border-radius: 99px;
}

.dbp-body::-webkit-scrollbar-thumb:hover {
  background: var(--st-accent, #128afa);
}

.dbp-body::-webkit-scrollbar-thumb:hover {
  background: rgba(148, 163, 184, 0.4);
}

.dbp-body::-webkit-scrollbar-corner {
  background: transparent;
}

.dbp-footer {
  flex-shrink: 0;
  display: flex;
  align-items: center;
  justify-content: flex-end;
  gap: 6px;
  padding: 8px 12px;
  border-top: 1px solid rgba(148, 163, 184, 0.16);
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.55);
}

.dbp-mono {
  font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  font-variant-numeric: tabular-nums;
}

.dbp-row {
  display: flex;
  gap: 6px;
  align-items: center;
  flex-wrap: wrap;
}

.dbp-row-between {
  justify-content: space-between;
}

.dbp-row.is-nowrap {
  flex-wrap: nowrap;
}

.dbp-flex1 {
  flex: 1;
  min-width: 0;
}

.dbp-btn {
  background: rgba(var(--st-btn-rgb, 30, 41, 59), 0.78);
  color: #e2e8f0;
  border: 1px solid rgba(var(--st-border-rgb, 148, 163, 184), 0.24);
  border-radius: 5px;
  padding: 4px 8px;
  font: 500 11px/1.2 var(--font-body, "IBM Plex Sans", "Segoe UI", system-ui, sans-serif);
  white-space: nowrap;
  flex-shrink: 0;
  cursor: pointer;
  transition: background-color 150ms ease, border-color 150ms ease, color 150ms ease;
}

.dbp-btn:hover:not(:disabled) {
  background: rgba(var(--st-btn-hover-rgb, 51, 65, 85), 0.9);
  border-color: rgba(var(--st-border-rgb, 148, 163, 184), 0.42);
}

.dbp-btn:disabled {
  opacity: 0.4;
  cursor: not-allowed;
}

.dbp-btn.is-active {
  background: rgba(var(--st-accent-rgb, 18, 138, 250), 0.24);
  border-color: var(--st-accent, #128afa);
  color: #ffffff;
}

.dbp-btn.is-committed {
  background: rgba(16, 185, 129, 0.22);
  border-color: rgba(16, 185, 129, 0.6);
  color: #a7f3d0;
}

.dbp-btn-primary {
  background: var(--st-accent, #128afa);
  border-color: var(--st-accent, #128afa);
  color: #ffffff;
}

.dbp-btn-primary:hover:not(:disabled) {
  background: var(--st-jprimary-hover, #0c74d6);
  border-color: var(--st-jprimary-hover, #0c74d6);
}

.dbp-btn-play {
  min-width: 26px;
  padding: 4px 6px;
  text-align: center;
}

.dbp-btn-danger:hover:not(:disabled) {
  background: rgba(239, 68, 68, 0.22);
  border-color: rgba(239, 68, 68, 0.5);
  color: #fecaca;
}

.dbp-seg {
  display: inline-flex;
  border: 1px solid rgba(148, 163, 184, 0.22);
  border-radius: 5px;
  overflow: hidden;
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.55);
  flex-shrink: 0;
}

.dbp-seg-btn {
  background: transparent;
  border: none;
  border-right: 1px solid rgba(148, 163, 184, 0.16);
  color: #94a3b8;
  padding: 4px 8px;
  font: 500 11px/1.2 var(--font-body, "IBM Plex Sans", "Segoe UI", system-ui, sans-serif);
  cursor: pointer;
  transition: background-color 150ms ease, color 150ms ease;
}

.dbp-seg-btn:last-child {
  border-right: none;
}

.dbp-seg-btn:hover {
  color: #f1f5f9;
  background: rgba(148, 163, 184, 0.1);
}

.dbp-seg-btn.is-active {
  background: var(--st-accent, #128afa);
  color: #ffffff;
}

.dbp-talk {
  font-size: 10px;
  color: #94a3b8;
  word-break: break-word;
}

.dbp-input,
.dbp-select {
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.72);
  color: #e2e8f0;
  color-scheme: dark;
  border: 1px solid rgba(var(--st-border-rgb, 148, 163, 184), 0.22);
  border-radius: 5px;
  padding: 4px 7px;
  font: 400 11px/1.25 var(--font-body, "IBM Plex Sans", "Segoe UI", system-ui, sans-serif);
  box-sizing: border-box;
  min-width: 0;
  outline: none;
  transition: border-color 150ms ease;
}

.dbp-select option {
  background: var(--st-panel, #0f1622);
  color: #e2e8f0;
}

.dbp-input:focus,
.dbp-select:focus {
  border-color: var(--st-accent, #128afa);
}

.dbp-bone-row {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 8px;
  padding: 4px 6px;
  border-radius: 5px;
  cursor: pointer;
  border: 1px solid transparent;
  transition: background-color 150ms ease, border-color 150ms ease;
}

.dbp-bone-row:hover {
  background: rgba(148, 163, 184, 0.08);
}

.dbp-bone-row.is-selected {
  background: rgba(var(--st-accent-rgb, 18, 138, 250), 0.16);
  border-color: rgba(var(--st-accent-rgb, 18, 138, 250), 0.35);
}

.dbp-ellipsis {
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  min-width: 0;
}

.dbp-slot-controls {
  display: flex;
  align-items: center;
  gap: 5px;
  min-width: 0;
}

.dbp-slider {
  flex: 1;
  min-width: 60px;
  accent-color: var(--st-accent, #128afa);
}

.dbp-slider-sm {
  flex: 1;
  min-width: 50px;
  accent-color: var(--st-accent, #128afa);
}

.dbp-val {
  width: 34px;
  text-align: right;
  font-size: 10px;
  color: #cbd5e1;
  flex-shrink: 0;
}

.dbp-wildcards {
  display: flex;
  flex-direction: column;
  gap: 4px;
  padding: 6px;
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.55);
  border: 1px solid rgba(148, 163, 184, 0.14);
  border-radius: 5px;
}

.dbp-batch {
  padding: 6px 8px;
  border: 1px solid rgba(var(--st-accent-rgb, 18, 138, 250), 0.4);
  background: rgba(var(--st-accent-rgb, 18, 138, 250), 0.12);
  border-radius: 5px;
}

.dbp-batch-label {
  font-size: 10px;
  font-weight: 600;
  color: var(--st-accent-soft, #93c5fd);
  white-space: nowrap;
  flex-shrink: 0;
}

.dbp-slot-item {
  display: flex;
  flex-direction: column;
  gap: 5px;
  padding: 7px 8px;
  border-radius: 6px;
  border: 1px solid rgba(148, 163, 184, 0.14);
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.42);
}

.dbp-slot-item.is-overridden {
  border-color: rgba(var(--st-accent-rgb, 18, 138, 250), 0.45);
  background: rgba(var(--st-accent-rgb, 18, 138, 250), 0.1);
}

.dbp-slot-item.is-checked {
  border-color: rgba(16, 185, 129, 0.45);
}

.dbp-slot-head {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 6px;
  min-width: 0;
}

.dbp-slot-left {
  display: flex;
  align-items: center;
  gap: 6px;
  min-width: 0;
  flex: 1;
}

.dbp-check {
  margin: 0;
  accent-color: var(--st-accent, #128afa);
  cursor: pointer;
  flex-shrink: 0;
}

.dbp-slot-meta {
  font-size: 10px;
  color: #94a3b8;
  max-width: 45%;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.dbp-anim-row {
  display: flex;
  align-items: center;
  gap: 6px;
  padding: 4px 6px;
  border-radius: 5px;
  border: 1px solid rgba(148, 163, 184, 0.1);
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.35);
  min-width: 0;
}

.dbp-anim-name {
  cursor: pointer;
}

.dbp-anim-name:hover {
  color: var(--st-accent-hi, #60a5fa);
}

.dbp-anim-dur {
  font-size: 10px;
  color: #94a3b8;
  flex-shrink: 0;
  white-space: nowrap;
}

.dbp-tag {
  font-size: 9px;
  font-weight: 600;
  padding: 2px 6px;
  border-radius: 999px;
  flex-shrink: 0;
}

.dbp-tag-mapped {
  background: rgba(16, 185, 129, 0.16);
  color: #6ee7b7;
  border: 1px solid rgba(16, 185, 129, 0.35);
}

.dbp-tag-unmapped {
  background: rgba(148, 163, 184, 0.14);
  color: #94a3b8;
  border: 1px solid rgba(148, 163, 184, 0.25);
}

.dbp-rule-group {
  display: flex;
  flex-direction: column;
  gap: 4px;
  padding: 8px;
  border-radius: 6px;
  border: 1px solid rgba(148, 163, 184, 0.14);
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.42);
}

.dbp-rule-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-family: var(--font-display, "Outfit", "Segoe UI", sans-serif);
  font-size: 11px;
  font-weight: 600;
  color: var(--st-accent-hi, #60a5fa);
  text-transform: lowercase;
  padding-bottom: 2px;
}

.dbp-slot-label {
  font-size: 10px;
  color: #94a3b8;
  flex-shrink: 0;
}

.dbp-slot-input {
  width: 52px;
  padding: 3px 5px;
  text-align: center;
  flex-shrink: 0;
}

.dbp-fade-item {
  display: flex;
  flex-direction: column;
  gap: 5px;
  padding: 5px 4px;
  border-top: 1px solid rgba(148, 163, 184, 0.1);
  min-width: 0;
}

.dbp-fade-toggle {
  display: flex;
  align-items: center;
  gap: 6px;
  font-size: 11px;
  color: #e2e8f0;
  cursor: pointer;
  min-width: 0;
}

.dbp-fade-controls {
  display: flex;
  align-items: center;
  gap: 5px;
  flex-wrap: wrap;
  padding-left: 18px;
  min-width: 0;
}

.dbp-fade-num {
  width: 56px;
  padding: 2px 5px;
  flex-shrink: 0;
}

.dbp-color-swatch {
  width: 24px;
  height: 22px;
  padding: 0;
  border: 1px solid rgba(148, 163, 184, 0.28);
  border-radius: 4px;
  background: transparent;
  cursor: pointer;
  flex-shrink: 0;
}

.dbp-fade-hex {
  width: 70px;
  padding: 2px 5px;
  flex-shrink: 0;
}

.dbp-sub-item {
  display: flex;
  flex-direction: column;
  gap: 5px;
  padding: 7px 8px;
  border-radius: 6px;
  border: 1px solid rgba(148, 163, 184, 0.14);
  background: rgba(var(--st-bar-rgb, 11, 17, 27), 0.42);
}

.dbp-sub-anim {
  width: 90px;
  flex-shrink: 0;
}

.dbp-sub-append {
  display: flex;
  align-items: center;
  gap: 3px;
  font-size: 10px;
  color: #cbd5e1;
  cursor: pointer;
  flex-shrink: 0;
}

.dbp-sub-textarea {
  width: 100%;
  resize: vertical;
  min-height: 38px;
  line-height: 1.35;
}

.dbp-timeline {
  position: fixed;
  bottom: 0;
  z-index: 9999;
  display: flex;
  flex-direction: column;
  gap: 6px;
  padding: 8px 12px;
  box-sizing: border-box;
  background: rgba(var(--st-panel-rgb, 15, 22, 34), 0.88);
  backdrop-filter: blur(12px);
  border-top: 1px solid rgba(148, 163, 184, 0.18);
  color: #e2e8f0;
  font: 400 11px/1.25 var(--font-body, "IBM Plex Sans", "Segoe UI", system-ui, sans-serif);
  transition: left 150ms ease, right 150ms ease;
}

.dbp-tl-top,
.dbp-tl-scrub {
  display: flex;
  align-items: center;
  gap: 6px;
  min-width: 0;
}

.dbp-tl-track {
  flex: 1;
  min-width: 0;
  font-size: 11px;
  color: var(--st-accent-soft, #93c5fd);
  padding: 0 6px;
}

.dbp-tl-track-wrap {
  position: relative;
  flex: 1;
  min-width: 120px;
  display: flex;
  align-items: center;
}

.dbp-tl-markers {
  position: absolute;
  inset: 0;
  pointer-events: none;
}

.dbp-tl-marker {
  pointer-events: auto;
  position: absolute;
  top: -12px;
  transform: translateX(-50%);
  padding: 0 4px;
  height: 13px;
  line-height: 12px;
  font-size: 9px;
  color: #cbd5e1;
  background: rgba(var(--st-card-rgb, 15, 23, 42), 0.88);
  border: 1px solid rgba(var(--st-border-rgb, 148, 163, 184), 0.4);
  border-radius: 3px;
  cursor: pointer;
}

.dbp-tl-marker:hover {
  color: #fff;
  border-color: var(--st-accent-hi, #60a5fa);
}

.dbp-tl-slider {
  width: 100%;
  min-width: 0;
}

.dbp-tl-time {
  display: flex;
  align-items: center;
  gap: 4px;
  flex-shrink: 0;
}

.dbp-tl-num {
  width: 72px;
  padding: 3px 5px;
  text-align: right;
}

.dbp-tl-dur {
  font-size: 11px;
  color: #94a3b8;
  white-space: nowrap;
}

.dbp-tl-pill {
  position: fixed;
  bottom: 10px;
  z-index: 9999;
  background: rgba(var(--st-panel-rgb, 15, 22, 34), 0.88);
  backdrop-filter: blur(12px);
  border: 1px solid rgba(148, 163, 184, 0.22);
  color: #e2e8f0;
  font: 500 11px/1.2 var(--font-body, "IBM Plex Sans", "Segoe UI", system-ui, sans-serif);
  padding: 5px 10px;
  border-radius: 999px;
  cursor: pointer;
  transition: border-color 150ms ease, background-color 150ms ease;
}

.dbp-tl-pill:hover {
  border-color: var(--st-accent, #128afa);
  background: rgba(var(--st-accent-rgb, 18, 138, 250), 0.16);
}
</style>
