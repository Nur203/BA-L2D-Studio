import { ref, shallowRef } from "vue";

const DEV_JSON_PATHS = new Set([
  "info.json",
  "playRule.json",
  "subtitles.json",
  "project.json",
  "bokeh.json",
  "glitter.json",
  "effects/postprocess.json",
  "effects/ChromaticAberration.json",
  "effects/ColorAdjustments.json",
  "effects/DepthOfField.json",
  "effects/LiftGammaGain.json",
  "effects/PaniniProjection.json",
]);

const ROLE_UI_TO_NATIVE = {
  eyeTrack: "look",
  headpat: "pat",
  headpat2: "pat2",
  cheek: "cheek",
  talk: "talk",
  none: "none",
};

let nextReqId = 1;
const pending = new Map();
const hostListeners = new Set();
let listenerInstalled = false;

function getWebView() {
  return window.chrome && window.chrome.webview ? window.chrome.webview : null;
}

function ensureHostListener() {
  if (listenerInstalled) return;
  const wv = getWebView();
  if (!wv || typeof wv.addEventListener !== "function") return;
  listenerInstalled = true;
  wv.addEventListener("message", (ev) => {
    const msg = ev && ev.data;
    if (!msg || typeof msg !== "object") return;
    if (
      (msg.type === "devCmdResult" ||
        msg.type === "devReadJsonResult" ||
        msg.type === "devSaveJsonResult" ||
        msg.type === "devSaveResult") &&
      msg.id != null
    ) {
      const entry = pending.get(msg.id);
      if (entry) {
        pending.delete(msg.id);
        clearTimeout(entry.timer);
        entry.resolve(msg);
      }
      return;
    }
    for (const fn of hostListeners) {
      try {
        fn(msg);
      } catch (_) {}
    }
  });
}

export function onHostMessage(fn) {
  ensureHostListener();
  hostListeners.add(fn);
  return () => hostListeners.delete(fn);
}

export function postHost(msg) {
  ensureHostListener();
  const wv = getWebView();
  if (wv && typeof wv.postMessage === "function") {
    wv.postMessage(msg);
    return true;
  }
  return false;
}

function callHost(type, extra = {}, timeoutMs = 4000) {
  ensureHostListener();
  const wv = getWebView();
  if (!wv || typeof wv.postMessage !== "function") {
    return Promise.resolve({ ok: false, error: "Native bridge unavailable" });
  }
  const id = nextReqId++;
  return new Promise((resolve) => {
    const timer = setTimeout(() => {
      pending.delete(id);
      resolve({ ok: false, error: "IPC timeout" });
    }, timeoutMs);
    pending.set(id, { resolve, timer });
    wv.postMessage({ type, id, ...extra });
  });
}

export async function devCmd(payload, timeoutMs = 3000) {
  const res = await callHost("devCmd", { payload }, timeoutMs);
  return res?.reply ?? { ok: false, error: res?.error || "IPC failed" };
}

export async function devReadJson(path) {
  const res = await callHost("devReadJson", { path }, 3000);
  if (res && typeof res.ok === "boolean") return res;
  return { ok: false, exists: false, path, content: "", error: "Read failed" };
}

export async function devSaveJson(path, content, reload = true) {
  const text = typeof content === "string" ? content : `${JSON.stringify(content, null, 2)}\n`;
  const res = await callHost("devSaveJson", { path, content: text, reload }, 4000);
  return { ok: Boolean(res?.ok), path: res?.path || path, error: res?.error || "" };
}

export function devGetHitboxes() {
  return devCmd({ cmd: "dev.getHitboxes" }, 2000);
}

export function devSetHitboxOverlay(patch = {}) {
  return devCmd({ cmd: "dev.setHitboxOverlay", ...patch }, 2000);
}

export function devSetHitbox(patch = {}) {
  return devCmd({ cmd: "dev.setHitbox", ...patch }, 2000);
}

export function devGetVfx() {
  return devCmd({ cmd: "dev.getVfx" }, 2000);
}

export function devSetVfx(patch = {}) {
  return devCmd({ cmd: "dev.setVfx", ...patch }, 3000);
}

let vfxInFlight = false;
let pendingVfxPatch = null;
let vfxScrubGuardUntil = 0;
export function devSetVfxQueued(patch = {}, onSettled = null) {
  vfxScrubGuardUntil = performance.now() + 280;
  if (pendingVfxPatch) {
    const mergedCfg = (pendingVfxPatch.cfg || patch.cfg)
      ? { ...(pendingVfxPatch.cfg || {}), ...(patch.cfg || {}) }
      : undefined;
    pendingVfxPatch = { ...pendingVfxPatch, ...patch };
    if (mergedCfg) pendingVfxPatch.cfg = mergedCfg;
  } else {
    pendingVfxPatch = { ...patch, ...(patch.cfg ? { cfg: { ...patch.cfg } } : {}) };
  }
  if (vfxInFlight) return;
  const flush = async () => {
    vfxInFlight = true;
    try {
      let lastRes = null;
      while (pendingVfxPatch) {
        const next = pendingVfxPatch;
        pendingVfxPatch = null;
        vfxScrubGuardUntil = performance.now() + 280;
        lastRes = await devSetVfx(next);
      }
      if (lastRes && typeof onSettled === "function") onSettled(lastRes);
    } finally {
      vfxInFlight = false;
    }
  };
  flush();
}

let hitboxInFlight = false;
let pendingHitboxPatch = null;
let hitboxScrubGuardUntil = 0;
export function devSetHitboxQueued(patch = {}, onSettled = null) {
  hitboxScrubGuardUntil = performance.now() + 280;
  if (pendingHitboxPatch && pendingHitboxPatch.key === patch.key) {
    pendingHitboxPatch = { ...pendingHitboxPatch, ...patch };
  } else {
    pendingHitboxPatch = { ...patch };
  }
  if (hitboxInFlight) return;
  const flush = async () => {
    hitboxInFlight = true;
    try {
      let lastRes = null;
      while (pendingHitboxPatch) {
        const next = pendingHitboxPatch;
        pendingHitboxPatch = null;
        hitboxScrubGuardUntil = performance.now() + 280;
        lastRes = await devSetHitbox(next);
      }
      if (lastRes && typeof onSettled === "function") onSettled(lastRes);
    } finally {
      hitboxInFlight = false;
    }
  };
  flush();
}

export function devSetPreviewCrop(patch = {}) {
  return devCmd({ cmd: "dev.setPreviewCrop", ...patch }, 2000);
}

export function devCapturePreview(opts = {}) {
  return devCmd({ cmd: "dev.capturePreview", ...opts }, 3000);
}

export function devGetPreviewStatus(includeData = true) {
  return devCmd({ cmd: "dev.getPreviewStatus", includeData }, 6000);
}

export function devSavePreview() {
  return devCmd({ cmd: "dev.savePreview" }, 5000);
}

export function devDiscardPreview() {
  return devCmd({ cmd: "dev.discardPreview" }, 2000);
}

let activeRefreshHook = null;

export function installHybridFetchBridge() {
  if (window.__baHybridFetchInstalled) return;
  window.__baHybridFetchInstalled = true;
  const origFetch = window.fetch.bind(window);
  window.fetch = async (input, init) => {
    try {
      const rawUrl = typeof input === "string" ? input : input?.url || "";
      const parsed = new URL(rawUrl, window.location.href);
      if (parsed.pathname === "/__dev/save") {
        const body = JSON.parse(String(init?.body || "{}"));
        const relPath = typeof body?.path === "string" ? body.path.trim() : "";
        const saved = await devSaveJson(relPath, body.content, true);
        if (saved.ok && typeof activeRefreshHook === "function") {
          setTimeout(() => activeRefreshHook?.(), 120);
        }
        return new Response(JSON.stringify(saved), {
          status: saved.ok ? 200 : 400,
          headers: { "Content-Type": "application/json" },
        });
      }
      const cleaned = parsed.pathname
        .replace(/^\/__ui\/devtools\//, "")
        .replace(/^\//, "");
      if ((!init?.method || init.method.toUpperCase() === "GET") && DEV_JSON_PATHS.has(cleaned)) {
        const rd = await devReadJson(cleaned);
        if (rd.ok && rd.exists && typeof rd.content === "string") {
          return new Response(rd.content, {
            status: 200,
            headers: { "Content-Type": "application/json" },
          });
        }
        return new Response("{}", { status: 404, headers: { "Content-Type": "application/json" } });
      }
    } catch (_) {}
    return origFetch(input, init);
  };
}

function resolveKeyedEntry(doc, sid) {
  if (!doc || typeof doc !== "object") return {};
  if (sid && doc[sid] != null) return doc[sid];
  if (doc.default != null) return doc.default;
  const firstKey = Object.keys(doc)[0];
  return firstKey ? doc[firstKey] : {};
}

function defaultPpState() {
  return {
    enabled: true,
    chromaticAberration: true,
    colorAdjustments: true,
    depthOfField: true,
    liftGammaGain: true,
    paniniProjection: false,
    linearColorSpace: true,
    hdrBuffer: true,
    hdrActive: true,
  };
}

function defaultPpParams() {
  return {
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
  };
}

export function createHybridBridge() {
  const spineProxy = shallowRef(null);
  const charSid = ref("default");
  const charInfo = shallowRef({});
  const playRule = shallowRef({});
  const subtitles = shallowRef([]);
  const externalSelectedBone = ref("");
  const hitboxState = ref({
    showHitboxOverlay: false,
    hitboxEditMode: false,
    selectedHitbox: "pat1",
    hitboxRev: 0,
    hitboxes: {},
  });
  const vfxState = ref(null);
  const stats = ref({
    fps: 0,
    frameMs: 0,
    width: 0,
    height: 0,
    loaded: false,
    charDir: "",
  });

  let lastHitboxRev = -1;
  let lastVfxRev = -1;
  let hitboxSyncInFlight = false;

  let trackState = {
    0: { name: "", time: 0, duration: 0, paused: false, loop: true, sampleAt: 0 },
    1: { name: "", time: 0, duration: 0, paused: false, loop: false, sampleAt: 0 },
  };
  const getInterpolatedTrackTime = (idx) => {
    const t = trackState[idx];
    if (!t || t.paused || !t.sampleAt || t.duration <= 0) return t ? t.time : 0;
    const elapsed = Math.max(0, (performance.now() - t.sampleAt) / 1000);
    const raw = t.time + elapsed;
    return t.loop ? (raw % t.duration) : Math.min(raw, t.duration);
  };
  let ppStateCache = defaultPpState();
  let ppParamsCache = defaultPpParams();
  let ppBaseline = defaultPpParams();
  let lastSlotOverrides = {};
  let lastCharDir = "";
  let cachedAnims = [];
  let pollTimer = null;
  let pollInFlight = false;
  let refreshInFlight = false;

  const syncPpFromNative = (pp, setBaseline = false) => {
    if (!pp || typeof pp !== "object") return;
    ppStateCache = {
      ...ppStateCache,
      enabled: Boolean(pp.enabled ?? ppStateCache.enabled),
      chromaticAberration: Boolean(pp.chromaticAberration ?? ppStateCache.chromaticAberration),
      colorAdjustments: Boolean(pp.colorAdjustments ?? ppStateCache.colorAdjustments),
      depthOfField: Boolean(pp.depthOfField ?? ppStateCache.depthOfField),
      liftGammaGain: Boolean(pp.liftGammaGain ?? ppStateCache.liftGammaGain),
      paniniProjection: Boolean(pp.paniniProjection ?? ppStateCache.paniniProjection),
      linearColorSpace: Boolean(pp.linearColorSpace ?? ppStateCache.linearColorSpace),
      hdrBuffer: Boolean(pp.hdrBuffer ?? ppStateCache.hdrBuffer),
      hdrActive: Boolean(pp.hdrActive ?? true),
    };
    const toVec4 = (v, fb) =>
      Array.isArray(v)
        ? { x: Number(v[0] ?? 1), y: Number(v[1] ?? 1), z: Number(v[2] ?? 1), w: Number(v[3] ?? 0) }
        : { ...fb };
    const cf = Array.isArray(pp.colorFilter)
      ? { r: Number(pp.colorFilter[0] ?? 1), g: Number(pp.colorFilter[1] ?? 1), b: Number(pp.colorFilter[2] ?? 1) }
      : { ...ppParamsCache.colorFilter };
    ppParamsCache = {
      postExposure: Number(pp.exposure ?? ppParamsCache.postExposure),
      contrast: Number(pp.contrast ?? ppParamsCache.contrast),
      saturation: Number(pp.saturation ?? ppParamsCache.saturation),
      colorFilter: cf,
      lift: toVec4(pp.lift, ppParamsCache.lift),
      gamma: toVec4(pp.gamma, ppParamsCache.gamma),
      gain: toVec4(pp.gain, ppParamsCache.gain),
      caIntensity: Number(pp.caIntensity ?? ppParamsCache.caIntensity),
      dofRadius: Number(pp.dofRadius ?? ppParamsCache.dofRadius),
      paniniDistance: Number(pp.paniniDist ?? ppParamsCache.paniniDistance),
      paniniCrop: Number(pp.paniniCrop ?? ppParamsCache.paniniCrop),
    };
    if (setBaseline) {
      ppBaseline = JSON.parse(JSON.stringify(ppParamsCache));
    }
  };

  let ppInFlight = false;
  let ppDirty = false;
  const pushPpToNative = () => {
    ppDirty = true;
    if (ppInFlight) return;
    const flush = async () => {
      ppInFlight = true;
      try {
        while (ppDirty) {
          ppDirty = false;
          const p = ppParamsCache;
          await devCmd({
            cmd: "dev.setPostProcess",
            postProcess: {
              enabled: ppStateCache.enabled,
              chromaticAberration: ppStateCache.chromaticAberration,
              colorAdjustments: ppStateCache.colorAdjustments,
              depthOfField: ppStateCache.depthOfField,
              liftGammaGain: ppStateCache.liftGammaGain,
              paniniProjection: ppStateCache.paniniProjection,
              linearColorSpace: ppStateCache.linearColorSpace,
              hdrBuffer: ppStateCache.hdrBuffer,
              exposure: p.postExposure,
              contrast: p.contrast,
              saturation: p.saturation,
              colorFilter: [p.colorFilter.r, p.colorFilter.g, p.colorFilter.b],
              caIntensity: p.caIntensity,
              dofRadius: p.dofRadius,
              paniniDist: p.paniniDistance,
              paniniCrop: p.paniniCrop,
              lift: [p.lift.x, p.lift.y, p.lift.z, p.lift.w],
              gamma: [p.gamma.x, p.gamma.y, p.gamma.z, p.gamma.w],
              gain: [p.gain.x, p.gain.y, p.gain.z, p.gain.w],
            },
          }, 1500);
        }
      } finally {
        ppInFlight = false;
      }
    };
    flush();
  };

  const buildSpineProxy = (bonesList, slotsList, animsList) => {
    const rawBones = (Array.isArray(bonesList) ? bonesList : []).map((b) => ({
      name: b.name,
      parent: b.parent ? { name: b.parent } : null,
      length: Number(b.length || 0),
    }));
    const rawSlots = (Array.isArray(slotsList) ? slotsList : []).map((s) => {
      const att = s.attachment ? { name: s.attachment } : null;
      return {
        data: { name: s.name, attachmentName: s.attachment || "" },
        attachment: att,
        getAttachment: () => att,
      };
    });
    const rawAnims = (Array.isArray(animsList) ? animsList : []).map((a) => ({
      name: a.name,
      duration: Number(a.duration || 0),
    }));
    return {
      mvp: null,
      skeleton: {
        data: { bones: rawBones, animations: rawAnims, defaultSkin: null },
        slots: rawSlots,
        bones: [],
        findBone: () => null,
        findSlot: () => null,
      },
    };
  };

  const HITBOX_INFO_KEYS = {
    pat1: "pat1Bounds",
    pat2: "pat2Bounds",
    talk: "talkBounds",
    talk2: "talk2Bounds",
    look: "lookBounds",
    cheek: "cheekBounds",
  };

  const applyHitboxesToCharInfo = (hbMap) => {
    if (!hbMap || typeof hbMap !== "object") return;
    const next = { ...(charInfo.value || {}) };
    for (const [k, infoKey] of Object.entries(HITBOX_INFO_KEYS)) {
      const h = hbMap[k];
      if (!h) continue;
      if (h.valid) {
        next[infoKey] = [
          Number(Number(h.hw).toFixed(4)),
          Number(Number(h.hh).toFixed(4)),
          Number(Number(h.ox).toFixed(4)),
          Number(Number(h.oy).toFixed(4)),
          Number(Number(h.rot).toFixed(4)),
        ];
      } else {
        delete next[infoKey];
      }
    }
    charInfo.value = next;
  };

  const refreshHitboxes = async () => {
    if (hitboxSyncInFlight) return hitboxState.value;
    hitboxSyncInFlight = true;
    try {
      const res = await devGetHitboxes();
      if (res?.ok) {
        lastHitboxRev = Number(res.hitboxRev ?? lastHitboxRev);
        hitboxState.value = {
          showHitboxOverlay: Boolean(res.showHitboxOverlay),
          hitboxEditMode: Boolean(res.hitboxEditMode),
          selectedHitbox: String(res.selectedHitbox || hitboxState.value.selectedHitbox || "pat1"),
          hitboxRev: lastHitboxRev,
          hitboxes: res.hitboxes || {},
        };
        applyHitboxesToCharInfo(res.hitboxes);
      }
      return hitboxState.value;
    } finally {
      hitboxSyncInFlight = false;
    }
  };

  const refreshVfx = async () => {
    const res = await devGetVfx();
    if (res?.ok) vfxState.value = res;
    return vfxState.value;
  };

  const refreshCharacterData = async () => {
    if (refreshInFlight) return;
    refreshInFlight = true;
    try {
      const [st, bonesRes, slotsRes, infoRes, prRes, subRes] = await Promise.all([
        devCmd({ cmd: "dev.getState" }, 1500),
        devCmd({ cmd: "dev.getBones" }, 2000),
        devCmd({ cmd: "dev.getSlots" }, 2000),
        devReadJson("info.json"),
        devReadJson("playRule.json"),
        devReadJson("subtitles.json"),
      ]);

      const sid = String(st?.sid || "default");
      charSid.value = sid;
      if (st?.charDir) lastCharDir = st.charDir;
      if (Array.isArray(st?.animations)) cachedAnims = st.animations;
      if (st?.postProcess) syncPpFromNative(st.postProcess, true);

      let parsedInfo = {};
      if (infoRes?.ok && infoRes.exists) {
        try {
          parsedInfo = resolveKeyedEntry(JSON.parse(infoRes.content), sid) || {};
        } catch (_) {}
      }
      let parsedPr = {};
      if (prRes?.ok && prRes.exists) {
        try {
          parsedPr = resolveKeyedEntry(JSON.parse(prRes.content), sid) || {};
        } catch (_) {}
      }
      let parsedSubs = [];
      if (subRes?.ok && subRes.exists) {
        try {
          const entry = resolveKeyedEntry(JSON.parse(subRes.content), sid);
          if (Array.isArray(entry)) parsedSubs = entry;
        } catch (_) {}
      }

      lastSlotOverrides =
        parsedInfo?.slotOverrides && typeof parsedInfo.slotOverrides === "object"
          ? { ...parsedInfo.slotOverrides }
          : {};
      charInfo.value = parsedInfo;
      playRule.value = parsedPr;
      subtitles.value = parsedSubs;

      if (bonesRes?.ok || slotsRes?.ok) {
        spineProxy.value = buildSpineProxy(
          bonesRes?.bones || [],
          slotsRes?.slots || [],
          cachedAnims,
        );
      }
      await Promise.all([refreshHitboxes(), refreshVfx()]);
    } finally {
      refreshInFlight = false;
    }
  };

  activeRefreshHook = refreshCharacterData;

  let slotInFlight = false;
  const pendingSlotPatches = new Map();
  const queueSlotOverride = (pattern, payload) => {
    pendingSlotPatches.set(pattern, payload);
    if (slotInFlight) return;
    const flush = async () => {
      slotInFlight = true;
      try {
        while (pendingSlotPatches.size > 0) {
          const batch = Array.from(pendingSlotPatches.values());
          pendingSlotPatches.clear();
          for (const item of batch) {
            await devCmd({ cmd: "dev.setSlotOverride", ...item }, 1500);
          }
        }
      } finally {
        slotInFlight = false;
      }
    };
    flush();
  };

  const syncSlotOverrides = (nextOverrides) => {
    const next = nextOverrides && typeof nextOverrides === "object" ? nextOverrides : {};
    const prev = lastSlotOverrides;
    const toAlpha = (raw) => {
      if (typeof raw === "number") return raw;
      if (raw && typeof raw === "object") {
        if (raw.visible === false) return 0;
        if (typeof raw.forceAlpha === "number") return raw.forceAlpha;
        if (typeof raw.alphaMult === "number") return raw.alphaMult;
        if (typeof raw.alpha === "number") return raw.alpha;
      }
      return 1;
    };
    const nextKeys = Object.keys(next);
    const prevKeys = Object.keys(prev);
    if (nextKeys.length === 0 && prevKeys.length > 0) {
      pendingSlotPatches.clear();
      devCmd({ cmd: "dev.setSlotOverride", clearAll: true });
    } else {
      for (const k of prevKeys) {
        if (!(k in next)) {
          queueSlotOverride(k, { pattern: k, remove: true });
        }
      }
      for (const k of nextKeys) {
        const a = toAlpha(next[k]);
        if (!(k in prev) || Math.abs(toAlpha(prev[k]) - a) > 1e-4) {
          queueSlotOverride(k, { pattern: k, alpha: a });
        }
      }
    }
    lastSlotOverrides = { ...next };
  };

  let timelineInFlight = false;
  let pendingTimeline = null;
  let timelineScrubGuardUntil = 0;
  const queueTimelinePatch = (patch) => {
    timelineScrubGuardUntil = performance.now() + 280;
    pendingTimeline = pendingTimeline ? { ...pendingTimeline, ...patch } : { ...patch };
    if (timelineInFlight) return;
    const flush = async () => {
      timelineInFlight = true;
      try {
        while (pendingTimeline) {
          const next = pendingTimeline;
          pendingTimeline = null;
          timelineScrubGuardUntil = performance.now() + 280;
          const res = await devCmd({ cmd: "dev.setTimeline", ...next }, 1500);
          if (res?.ok && !pendingTimeline) {
            const now = performance.now();
            if (typeof res.time === "number") {
              trackState[0].time = res.time;
              trackState[0].sampleAt = now;
            }
            if (typeof res.duration === "number") trackState[0].duration = res.duration;
            if (typeof res.paused === "boolean") {
              trackState[0].paused = res.paused;
              trackState[1].paused = res.paused;
            }
            if (typeof res.loop === "boolean") trackState[0].loop = res.loop;
          }
        }
      } finally {
        timelineInFlight = false;
      }
    };
    flush();
  };

  let zoomInFlight = false;
  let pendingZoom = null;
  const queueCanvasZoom = (zoom) => {
    pendingZoom = zoom;
    if (zoomInFlight) return;
    const flush = async () => {
      zoomInFlight = true;
      try {
        while (pendingZoom !== null) {
          const z = pendingZoom;
          pendingZoom = null;
          await devCmd({ cmd: "dev.setCanvasZoom", zoom: z }, 1500);
        }
      } finally {
        zoomInFlight = false;
      }
    };
    flush();
  };

  const devControlsProxy = {
    devGetTrackTime: (track) => {
      const idx = track === 1 ? 1 : 0;
      const t = trackState[idx];
      return { ...t, time: getInterpolatedTrackTime(idx) };
    },
    devPlayAnim: (track, name, loop) => {
      const idx = track === 1 ? 1 : 0;
      trackState[idx].time = 0;
      trackState[idx].sampleAt = performance.now();
      trackState[idx].loop = Boolean(loop);
      devCmd({ cmd: "dev.setAnim", track: idx, name, loop: Boolean(loop) });
    },
    devSetPaused: (_track, paused) => {
      const p = Boolean(paused);
      const now = performance.now();
      const cur0 = getInterpolatedTrackTime(0);
      const cur1 = getInterpolatedTrackTime(1);
      trackState[0].time = cur0;
      trackState[0].sampleAt = now;
      trackState[0].paused = p;
      trackState[1].time = cur1;
      trackState[1].sampleAt = now;
      trackState[1].paused = p;
      queueTimelinePatch({ paused: p });
    },
    devSeekAnim: (_track, time) => {
      const t = Number(time) || 0;
      trackState[0].time = t;
      trackState[0].sampleAt = performance.now();
      queueTimelinePatch({ time: t });
    },
    devClearTrack: (track) => {
      devCmd({ cmd: "dev.setAnim", track: track === 1 ? 1 : 0, clear: true });
    },
    devResetIdle: () => {
      trackState[0].time = 0;
      trackState[0].sampleAt = performance.now();
      devCmd({ cmd: "dev.setAnim", resetIdle: true });
    },
    devSetPureMode: (enabled) => {
      devCmd({ cmd: "dev.setPureMode", enabled: Boolean(enabled) });
    },
    devSetCanvasZoom: (z) => {
      const zoom = Number(z);
      if (Number.isFinite(zoom)) {
        queueCanvasZoom(zoom);
      }
    },
    devPreviewSubtitle: (payload) => {
      if (!payload) return;
      devCmd({
        cmd: "dev.previewSubtitle",
        text: String(payload.text || ""),
        prevText: String(payload.prevText || ""),
        file: String(payload.file || ""),
        withAudio: Boolean(payload.file),
        pin: Boolean(payload.pin),
      });
    },
    devApplyPlayRule: () => {},
    devSetOverlay: (patch) => {
      if (patch && typeof patch === "object") {
        devCmd({ cmd: "dev.setOverlay", ...patch });
      }
    },
    devSetBoneRole: (bone, uiRole) => {
      if (!bone) return;
      const role = ROLE_UI_TO_NATIVE[uiRole] ?? "none";
      devCmd({ cmd: "dev.setBoneRole", bone, role });
    },
    devAutoMapBones: (overwrite) => {
      devCmd({ cmd: "dev.autoMapBones", overwrite: Boolean(overwrite) });
    },
    getPostProcessState: () => ({ ...ppStateCache }),
    setPostProcessState: (patch) => {
      if (patch && typeof patch === "object") {
        Object.assign(ppStateCache, patch);
        if ("hdrBuffer" in patch) ppStateCache.hdrActive = Boolean(patch.hdrBuffer);
        pushPpToNative();
      }
      return { ...ppStateCache };
    },
    getPostProcessParams: () => JSON.parse(JSON.stringify(ppParamsCache)),
    setPostProcessParams: (patch) => {
      if (!patch || typeof patch !== "object") return;
      for (const [k, v] of Object.entries(patch)) {
        if (v && typeof v === "object" && ppParamsCache[k] && typeof ppParamsCache[k] === "object") {
          Object.assign(ppParamsCache[k], v);
        } else if (k in ppParamsCache) {
          ppParamsCache[k] = v;
        }
      }
      pushPpToNative();
    },
    resetPostProcessParams: () => {
      ppParamsCache = JSON.parse(JSON.stringify(ppBaseline));
      pushPpToNative();
      return JSON.parse(JSON.stringify(ppParamsCache));
    },
    getPostProcessJsonFiles: () => {
      const p = ppParamsCache;
      return {
        "effects/postprocess.json": {
          enabled: ppStateCache.enabled,
          chromaticAberration: ppStateCache.chromaticAberration,
          colorAdjustments: ppStateCache.colorAdjustments,
          depthOfField: ppStateCache.depthOfField,
          liftGammaGain: ppStateCache.liftGammaGain,
          paniniProjection: ppStateCache.paniniProjection,
          linearColorSpace: ppStateCache.linearColorSpace,
          hdrBuffer: ppStateCache.hdrBuffer,
          exposure: p.postExposure,
          contrast: p.contrast,
          saturation: p.saturation,
          colorFilter: [p.colorFilter.r, p.colorFilter.g, p.colorFilter.b],
          caIntensity: p.caIntensity,
          dofRadius: p.dofRadius,
          paniniDist: p.paniniDistance,
          paniniCrop: p.paniniCrop,
          lift: [p.lift.x, p.lift.y, p.lift.z, p.lift.w],
          gamma: [p.gamma.x, p.gamma.y, p.gamma.z, p.gamma.w],
          gain: [p.gain.x, p.gain.y, p.gain.z, p.gain.w],
        },
      };
    },
  };

  let pollFocused = true;
  let blurPollSkip = 0;
  const onFocus = () => { pollFocused = true; blurPollSkip = 0; };
  const onBlur = () => { pollFocused = false; };

  const pollOnce = async () => {
    if (pollInFlight || timelineInFlight || ppInFlight || zoomInFlight || vfxInFlight || hitboxInFlight || slotInFlight || document.visibilityState !== "visible") return;
    if (!pollFocused) {
      blurPollSkip = (blurPollSkip + 1) % 3;
      if (blurPollSkip !== 0) return;
    }
    pollInFlight = true;
    try {
      const st = await devCmd({ cmd: "dev.getState" }, 400);
      if (st?.ok) {
        stats.value = {
          fps: Number(st.fps || 0),
          frameMs: Number(st.frameMs || 0),
          width: Number(st.width || 0),
          height: Number(st.height || 0),
          loaded: Boolean(st.loaded),
          charDir: String(st.charDir || ""),
        };
        const now = performance.now();
        const guardTimeline = timelineInFlight || pendingTimeline !== null || now < timelineScrubGuardUntil;
        const paused = guardTimeline ? trackState[0].paused : Boolean(st.paused);
        if (st.track0) {
          trackState[0] = {
            name: String(st.track0.name || ""),
            time: guardTimeline ? trackState[0].time : Number(st.track0.time || 0),
            duration: Number(st.track0.duration || 0),
            paused,
            loop: typeof st.track0.loop === "boolean" ? st.track0.loop : trackState[0].loop,
            sampleAt: guardTimeline ? trackState[0].sampleAt : now,
          };
        }
        if (st.track1) {
          trackState[1] = {
            name: String(st.track1.name || ""),
            time: Number(st.track1.time || 0),
            duration: Number(st.track1.duration || 0),
            paused,
            loop: typeof st.track1.loop === "boolean" ? st.track1.loop : trackState[1].loop,
            sampleAt: now,
          };
        }
        if (typeof st.selectedBone === "string" && st.selectedBone !== externalSelectedBone.value) {
          externalSelectedBone.value = st.selectedBone;
        }
        const guardHitbox = hitboxInFlight || pendingHitboxPatch !== null || now < hitboxScrubGuardUntil;
        if (!guardHitbox && typeof st.hitboxRev === "number" && st.hitboxRev !== lastHitboxRev) {
          lastHitboxRev = st.hitboxRev;
          refreshHitboxes();
        }
        const guardVfx = vfxInFlight || pendingVfxPatch !== null || now < vfxScrubGuardUntil;
        if (!guardVfx && typeof st.vfxBrushRadius === "number" && vfxState.value?.edit) {
          if (vfxState.value.edit.brushRadius !== st.vfxBrushRadius) {
            vfxState.value = {
              ...vfxState.value,
              edit: { ...vfxState.value.edit, brushRadius: st.vfxBrushRadius },
            };
          }
        }
        if (!guardVfx && typeof st.vfxRev === "number" && st.vfxRev !== lastVfxRev) {
          lastVfxRev = st.vfxRev;
          refreshVfx();
        }
        if (st.loaded && (!spineProxy.value || (st.charDir && st.charDir !== lastCharDir))) {
          refreshCharacterData();
        }
      }
    } finally {
      pollInFlight = false;
    }
  };

  const startPolling = () => {
    if (pollTimer !== null) return;
    window.addEventListener("focus", onFocus);
    window.addEventListener("blur", onBlur);
    pollOnce();
    pollTimer = setInterval(pollOnce, 120);
  };

  const stopPolling = () => {
    window.removeEventListener("focus", onFocus);
    window.removeEventListener("blur", onBlur);
    activeRefreshHook = null;
    if (pollTimer !== null) {
      clearInterval(pollTimer);
      pollTimer = null;
    }
  };

  return {
    spineProxy,
    charSid,
    charInfo,
    playRule,
    subtitles,
    externalSelectedBone,
    hitboxState,
    vfxState,
    stats,
    devControlsProxy,
    syncSlotOverrides,
    refreshCharacterData,
    refreshHitboxes,
    refreshVfx,
    startPolling,
    stopPolling,
  };
}
