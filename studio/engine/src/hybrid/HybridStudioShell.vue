<script setup>
import { ref, computed, onMounted, onUnmounted, watch } from "vue";
import DevBonePicker from "../components/DevBonePicker.vue";
import HybridHitboxBar from "./HybridHitboxBar.vue";
import HybridBokehPanel from "./HybridBokehPanel.vue";
import HybridGlitterPanel from "./HybridGlitterPanel.vue";
import HybridPreviewPanel from "./HybridPreviewPanel.vue";
import { createBaTransition } from "./baTransition.js";
import {
  createHybridBridge,
  devDiscardPreview,
  devReadJson,
  devSaveJson,
  devSetHitboxOverlay,
  devSetPreviewCrop,
  devSetVfx,
  onHostMessage,
  postHost,
} from "./nativeBridge.js";

const TOP_H = 42;
const JSON_FILES = [
  "info.json",
  "playRule.json",
  "subtitles.json",
  "project.json",
  "bokeh.json",
  "glitter.json",
];

const bridge = createHybridBridge();
const {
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
} = bridge;

const activePickerTab = ref("bones");

const pickerRef = ref(null);
const devUiOpen = ref(true);
const chars = ref([]);
const selectedCharIndex = ref(-1);
const isWallpaperLive = ref(false);
const lastInsets = ref({ left: 424, bottom: 72 });
const baTrRootRef = ref(null);
let baTrCtrl = null;
const REDUCED_MOTION = Boolean(window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches);
let baTrTheme = (() => {
  try {
    const q = new URLSearchParams(window.location.search).get("theme");
    if (q === "plana" || q === "arona") return q;
    return localStorage.getItem("shittim_theme") === "plana" ? "plana" : "arona";
  } catch {
    return "arona";
  }
})();
const applyStudioTheme = (th) => {
  if (th) {
    baTrTheme = th === "plana" ? "plana" : "arona";
    try { localStorage.setItem("shittim_theme", baTrTheme); } catch {}
  }
  document.documentElement.dataset.studioTheme = baTrTheme;
  baTrCtrl?.setTheme(baTrTheme);
};
let baTrHoldSeq = 0;
const waitVisibleFrames = (count, seq, cb) => {
  if (seq !== baTrHoldSeq) return;
  if (document.hidden) {
    document.addEventListener("visibilitychange", () => waitVisibleFrames(count, seq, cb), { once: true });
    return;
  }
  if (count <= 0) {
    cb();
    return;
  }
  requestAnimationFrame(() => waitVisibleFrames(count - 1, seq, cb));
};
const baTrHold = (th, token = 0) => {
  const seq = ++baTrHoldSeq;
  applyStudioTheme(th);
  if (!baTrCtrl) {
    postHost({ type: "baTransitionHoldReady", token });
    return;
  }
  baTrCtrl.hold();
  waitVisibleFrames(2, seq, () => {
    postHost({ type: "baTransitionHoldReady", token });
  });
};
const baTrReveal = (th) => {
  ++baTrHoldSeq;
  applyStudioTheme(th);
  if (!baTrCtrl) {
    postHost({ type: "baTransitionRevealDone" });
    return;
  }
  if (REDUCED_MOTION) {
    baTrCtrl.hide();
    postHost({ type: "baTransitionRevealDone" });
    return;
  }
  baTrCtrl.reveal().then(() => {
    postHost({ type: "baTransitionRevealDone" });
  });
};
const baTrCover = (cb) => {
  if (!baTrCtrl || REDUCED_MOTION) {
    if (cb) cb();
    return;
  }
  baTrCtrl.setTheme(baTrTheme);
  baTrCtrl.cover().then(() => {
    if (cb) cb();
  });
};
const onBackToLibrary = () => {
  postHost({ type: "beginBackToLibrary" });
  baTrCover(() => {
    baTrCtrl?.stop();
    postHost({ type: "backToLibrary" });
  });
};
const onExportActiveWE = () => {
  postHost({ type: "beginBackToLibrary" });
  baTrCover(() => {
    baTrCtrl?.stop();
    postHost({ type: "exportActiveWE" });
  });
};

// Raw JSON editor state
const jsonFile = ref("info.json");
const jsonText = ref("");
const jsonStatus = ref("");
const jsonLoading = ref(false);
const jsonSaving = ref(false);
let jsonStatusTimer = null;

const jsonError = computed(() => {
  if (!jsonText.value.trim()) return "Empty JSON";
  try {
    JSON.parse(jsonText.value);
    return "";
  } catch (err) {
    return err?.message || "Invalid JSON";
  }
});

const fpsText = computed(() => {
  const s = stats.value;
  const fps = Math.round(s.fps || 0);
  const ms = (s.frameMs || 0).toFixed(1);
  const dims = s.width && s.height ? `${s.width}×${s.height}` : "—";
  return `${fps} FPS · ${ms} ms · ${dims}`;
});

const flashJsonStatus = (msg) => {
  clearTimeout(jsonStatusTimer);
  jsonStatus.value = msg;
  jsonStatusTimer = setTimeout(() => {
    jsonStatus.value = "";
  }, 2400);
};

const loadJsonFile = async (relPath = jsonFile.value) => {
  jsonLoading.value = true;
  try {
    const res = await devReadJson(relPath);
    if (res?.ok && res.exists) {
      jsonText.value = res.content || "";
    } else if (res?.ok) {
      jsonText.value = "{\n}\n";
      flashJsonStatus(`${relPath} not found (new)`);
    } else {
      flashJsonStatus(`Read failed: ${res?.error || relPath}`);
    }
  } finally {
    jsonLoading.value = false;
  }
};

const formatJson = () => {
  if (jsonError.value) return;
  try {
    jsonText.value = `${JSON.stringify(JSON.parse(jsonText.value), null, 2)}\n`;
    flashJsonStatus("Formatted");
  } catch (err) {
    flashJsonStatus(`Format error: ${err?.message || err}`);
  }
};

const saveRawJson = async () => {
  if (jsonError.value || jsonSaving.value) return;
  jsonSaving.value = true;
  try {
    const res = await devSaveJson(jsonFile.value, jsonText.value, true);
    if (res.ok) {
      flashJsonStatus(`Saved ${jsonFile.value} & reloaded!`);
      setTimeout(() => refreshCharacterData(), 150);
    } else {
      flashJsonStatus(`Save failed: ${res.error || "error"}`);
    }
  } finally {
    jsonSaving.value = false;
  }
};

watch(jsonFile, (next) => {
  loadJsonFile(next);
});

const openJsonFileInTab = (file) => {
  jsonFile.value = file;
  pickerRef.value?.openTab?.("json");
};

const onViewportInsets = (insets) => {
  const left = Math.max(44, Math.round(Number(insets?.left || 0)));
  const bottom = Math.max(0, Math.round(Number(insets?.bottom || 0)));
  lastInsets.value = { left, bottom };
  if (devUiOpen.value) {
    postHost({ type: "devResizePanel", width: left, top: TOP_H, bottom });
  }
};

const setDevUiOpen = (open) => {
  const next = Boolean(open);
  if (devUiOpen.value === next) return;
  devUiOpen.value = next;
  if (!next) {
    devSetVfx({ mode: "", maskVisible: false, brushActive: false, manualMode: false, showClearance: false });
    devSetPreviewCrop({ active: false });
    devDiscardPreview();
  } else if (activePickerTab.value === "preview") {
    devSetPreviewCrop({ active: true });
  }
  if (next) {
    postHost({
      type: "devToggleUi",
      open: true,
      width: lastInsets.value.left,
      top: TOP_H,
      bottom: lastInsets.value.bottom,
    });
  } else {
    postHost({ type: "devToggleUi", open: false, top: TOP_H });
  }
};

const toggleDevUi = () => setDevUiOpen(!devUiOpen.value);

const toggleHitboxMode = async () => {
  const next = !(hitboxState.value.showHitboxOverlay && hitboxState.value.hitboxEditMode);
  const res = await devSetHitboxOverlay({ show: next, editMode: next });
  if (res?.ok) {
    hitboxState.value = {
      ...hitboxState.value,
      showHitboxOverlay: Boolean(res.showHitboxOverlay),
      hitboxEditMode: Boolean(res.hitboxEditMode),
    };
    if (next) refreshHitboxes();
  }
};

const onActiveTabChange = async (tab) => {
  const prev = activePickerTab.value;
  activePickerTab.value = tab || "";
  if (tab === "preview") {
    devSetPreviewCrop({ active: true });
  } else if (prev === "preview") {
    devSetPreviewCrop({ active: false });
    devDiscardPreview();
  }
  if (tab === "bokeh" || tab === "glitter") {
    const res = await devSetVfx({
      mode: tab,
      maskVisible: true,
      brushActive: true,
      brushErase: false,
      manualMode: false,
      showClearance: tab === "bokeh",
    });
    if (res?.ok) vfxState.value = res;
    else refreshVfx();
  } else if (prev === "bokeh" || prev === "glitter") {
    const res = await devSetVfx({
      mode: "",
      maskVisible: false,
      brushActive: false,
      manualMode: false,
      showClearance: false,
    });
    if (res?.ok) vfxState.value = res;
  }
};

let charRefreshTimer = null;

const onCharSelect = (e) => {
  const idx = Number(e.target.value);
  if (!Number.isFinite(idx)) return;
  selectedCharIndex.value = idx;
  postHost({ type: "switchStudioChar", index: idx });
  clearTimeout(charRefreshTimer);
  charRefreshTimer = setTimeout(() => {
    refreshCharacterData();
    loadJsonFile(jsonFile.value);
  }, 200);
};

const onToggleWallpaper = () => {
  if (isWallpaperLive.value) {
    postHost({ type: "stopWallpaper" });
  } else {
    postHost({ type: "setWallpaper", index: selectedCharIndex.value });
  }
};

const onReload = () => {
  postHost({ type: "reloadStudio" });
  clearTimeout(charRefreshTimer);
  charRefreshTimer = setTimeout(() => {
    refreshCharacterData();
    loadJsonFile(jsonFile.value);
  }, 200);
};

const onKeyDown = (e) => {
  if (e.key === "F2") {
    e.preventDefault();
    toggleDevUi();
  } else if (e.altKey && (e.key === "h" || e.key === "H")) {
    e.preventDefault();
    toggleHitboxMode();
  }
};

let unsubHost = null;

onMounted(() => {
  if (baTrRootRef.value) {
    baTrCtrl = createBaTransition(baTrRootRef.value);
    applyStudioTheme(baTrTheme);
    baTrCtrl.hold();
  } else {
    applyStudioTheme(baTrTheme);
  }
  unsubHost = onHostMessage((msg) => {
    if (msg.type === "studioOverlayState") {
      if (msg.theme) applyStudioTheme(msg.theme);
      if (Array.isArray(msg.chars)) chars.value = msg.chars;
      if (typeof msg.selectedIndex === "number") selectedCharIndex.value = msg.selectedIndex;
      isWallpaperLive.value = Boolean(msg.isLive);
      refreshCharacterData();
      loadJsonFile(jsonFile.value);
    } else if (msg.type === "wallpaperState") {
      if (typeof msg.running === "boolean") isWallpaperLive.value = msg.running;
    } else if (msg.type === "uiTheme") {
      applyStudioTheme(msg.theme);
    } else if (msg.type === "baTransitionHold") {
      baTrHold(msg.theme, msg.token || 0);
    } else if (msg.type === "baTransitionReveal") {
      baTrReveal(msg.theme);
    } else if (msg.type === "baTransitionHide") {
      ++baTrHoldSeq;
      if (msg.theme) applyStudioTheme(msg.theme);
      baTrCtrl?.hide();
    }
  });
  window.addEventListener("keydown", onKeyDown);
  document.addEventListener("click", onSliderValClick);
  postHost({ type: "studioOverlayReady" });
  startPolling();
  refreshCharacterData();
  loadJsonFile(jsonFile.value);
});

function onSliderValClick(e) {
  const valEl = e.target?.closest?.(".dbp-val, .hp-val");
  if (!valEl || valEl.dataset.editing === "1") return;
  let node = valEl.parentElement;
  let range = null;
  for (let i = 0; i < 4 && node; i++, node = node.parentElement) {
    const ranges = node.querySelectorAll('input[type="range"]');
    if (ranges.length === 1) { range = ranges[0]; break; }
  }
  if (!range || range.disabled) return;
  e.preventDefault();
  e.stopPropagation();

  const labelText = (valEl.textContent || "").trim();
  const isPercent = /%\s*$/.test(labelText) && Number(range.max) <= 1.05;
  const isRad = /\brad\b/i.test(labelText);
  const cur = Number(range.value);

  const inp = document.createElement("input");
  inp.type = "text";
  inp.inputMode = "decimal";
  inp.className = "inline-val-input";
  inp.value = isPercent
    ? String(Math.round(cur * 100))
    : (Number.isFinite(cur) ? String(cur) : "");

  valEl.dataset.editing = "1";
  valEl.style.display = "none";
  valEl.insertAdjacentElement("afterend", inp);
  inp.focus();
  inp.select();

  let finished = false;
  const finish = (commit) => {
    if (finished) return;
    finished = true;
    if (commit) {
      const raw = inp.value.trim();
      const typedDeg = isRad && /(?:deg|°)\s*$/i.test(raw);
      const cleaned = raw.replace(",", ".").replace(/[^\d.eE+-]/g, "");
      let num = Number(cleaned);
      if (cleaned !== "" && Number.isFinite(num)) {
        if (isPercent) num = num / 100;
        else if (typedDeg) num = (num * Math.PI) / 180;
        const mn = Number(range.min);
        const mx = Number(range.max);
        if (range.min !== "" && Number.isFinite(mn) && num < mn) num = mn;
        if (range.max !== "" && Number.isFinite(mx) && num > mx) num = mx;
        range.value = String(num);
        range.dispatchEvent(new Event("input", { bubbles: true }));
        range.dispatchEvent(new Event("change", { bubbles: true }));
      }
    }
    inp.remove();
    valEl.style.display = "";
    delete valEl.dataset.editing;
  };

  inp.addEventListener("keydown", (ke) => {
    if (ke.key === "Enter") { ke.preventDefault(); ke.stopPropagation(); finish(true); }
    else if (ke.key === "Escape") { ke.preventDefault(); ke.stopPropagation(); finish(false); }
    else { ke.stopPropagation(); }
  });
  inp.addEventListener("blur", () => finish(true));
}

onUnmounted(() => {
  unsubHost?.();
  window.removeEventListener("keydown", onKeyDown);
  document.removeEventListener("click", onSliderValClick);
  stopPolling();
  clearTimeout(jsonStatusTimer);
  clearTimeout(charRefreshTimer);
  baTrCtrl?.destroy();
  baTrCtrl = null;
  devSetVfx({ mode: "", maskVisible: false, brushActive: false, manualMode: false, showClearance: false });
  devSetHitboxOverlay({ show: false, editMode: false });
  devSetPreviewCrop({ active: false });
  devDiscardPreview();
});
</script>

<template>
  <div class="hs-root">
    <div id="ba-transition-root" ref="baTrRootRef" class="ba-active" aria-hidden="true">
      <div id="ba-stage">
        <canvas id="ba-canvas" />
        <div id="ba-slit-glow" />
        <div id="ba-logo-layer">
          <div id="ba-logo-wrap">
            <svg id="ba-logo-svg" viewBox="0 0 240 240" xmlns="http://www.w3.org/2000/svg">
              <defs>
                <filter id="ba-halo-glow" x="-30%" y="-30%" width="160%" height="160%">
                  <feGaussianBlur in="SourceGraphic" stdDeviation="4.0" result="blur" />
                  <feMerge>
                    <feMergeNode in="blur" />
                    <feMergeNode in="SourceGraphic" />
                  </feMerge>
                </filter>
                <filter id="ba-s-glow" x="-20%" y="-20%" width="140%" height="140%">
                  <feDropShadow dx="0" dy="0" stdDeviation="1.8" flood-color="#ffffff" flood-opacity="0.58" />
                  <feDropShadow id="ba-s-glow-flood" dx="0" dy="0" stdDeviation="5.5" flood-color="#7cd0ff" flood-opacity="0.28" />
                </filter>
                <linearGradient id="ba-halo-grad" x1="15%" y1="10%" x2="85%" y2="90%">
                  <stop id="ba-halo-stop-0" offset="0%" stop-color="#8ed8ff" stop-opacity="0.92" />
                  <stop id="ba-halo-stop-1" offset="50%" stop-color="#dff6ff" stop-opacity="0.96" />
                  <stop id="ba-halo-stop-2" offset="100%" stop-color="#76ceff" stop-opacity="0.92" />
                </linearGradient>
              </defs>
              <g id="ba-halo-group" opacity="0">
                <circle id="ba-halo-aura" cx="120" cy="120" r="106" fill="none" stroke="#8ed8ff" stroke-opacity="0.24" stroke-width="16" filter="url(#ba-halo-glow)" />
                <circle cx="120" cy="120" r="106" fill="none" stroke="url(#ba-halo-grad)" stroke-width="11" />
              </g>
              <g id="ba-s-group" filter="url(#ba-s-glow)" opacity="0">
                <polygon fill="#ffffff" points="88.25,37.50 151.75,37.50 166.24,62.60 73.76,62.60" />
                <polygon fill="#ffffff" points="136.00,65.20 167.51,65.20 151.75,92.50" />
                <polygon fill="#ffffff" points="104.12,65.20 135.24,119.10 119.36,146.60 88.25,92.70" />
                <polygon fill="#ffffff" points="136.52,121.30 167.63,175.00 151.75,202.50 88.25,202.50 72.37,175.00 88.25,147.50 104.12,175.00 135.88,175.00 120.64,148.80" />
              </g>
            </svg>
          </div>
        </div>
      </div>
    </div>

    <header class="hs-topbar">
      <div class="hs-left">
        <button type="button" class="hs-btn" @click="onBackToLibrary">
          ← Library
        </button>
        <span class="hs-badge">DEVTOOLS</span>
        <select
          class="hs-select"
          :value="selectedCharIndex"
          aria-label="Select Character"
          @change="onCharSelect"
        >
          <option v-for="c in chars" :key="c.index" :value="c.index">
            {{ c.title }}
          </option>
        </select>
      </div>

      <div class="hs-right">
        <button
          type="button"
          class="hs-btn"
          :class="isWallpaperLive ? 'hs-btn-live' : 'hs-btn-primary'"
          @click="onToggleWallpaper"
        >
          {{ isWallpaperLive ? "Stop Wallpaper" : "Set Wallpaper" }}
        </button>
        <button type="button" class="hs-btn" @click="onReload">Reload</button>
        <button type="button" class="hs-btn" @click="onExportActiveWE">
          Export WE
        </button>
        <button
          type="button"
          class="hs-btn"
          :class="{ 'hs-btn-on': devUiOpen }"
          title="Toggle DevTools UI (F2)"
          @click="toggleDevUi"
        >
          DevTools: {{ devUiOpen ? "ON" : "OFF" }}
        </button>
        <span class="hs-fps">{{ fpsText }}</span>
      </div>
    </header>

    <DevBonePicker
      v-if="devUiOpen"
      ref="pickerRef"
      :hybrid-mode="true"
      :top-offset="TOP_H"
      :spine="spineProxy"
      :char-sid="charSid"
      :char-info="charInfo"
      :play-rule="playRule"
      :subtitles="subtitles"
      :dev-controls="devControlsProxy"
      :external-selected-bone="externalSelectedBone"
      @update:slot-overrides="syncSlotOverrides"
      @update:viewport-insets="onViewportInsets"
      @update:active-tab="onActiveTabChange"
      @request-close="setDevUiOpen(false)"
    >
      <template #bones-hitbox>
        <HybridHitboxBar
          :state="hitboxState"
          :char-sid="charSid"
          @toggle="toggleHitboxMode"
          @refresh="refreshHitboxes"
          @saved="refreshCharacterData"
        />
      </template>

      <template #tab-json>
        <div class="hs-json-wrap">
          <div class="hs-json-bar">
            <select v-model="jsonFile" class="hs-json-select" aria-label="JSON File">
              <option v-for="f in JSON_FILES" :key="f" :value="f">{{ f }}</option>
            </select>
            <button type="button" class="hs-jbtn" :disabled="jsonLoading" @click="loadJsonFile()">
              Reload
            </button>
            <button type="button" class="hs-jbtn" :disabled="Boolean(jsonError)" @click="formatJson">
              Format
            </button>
          </div>

          <div class="hs-json-valid" :class="jsonError ? 'is-err' : 'is-ok'">
            <span v-if="jsonError">✕ {{ jsonError }}</span>
            <span v-else>✓ Valid JSON</span>
            <span v-if="jsonStatus" class="hs-json-status">{{ jsonStatus }}</span>
          </div>

          <textarea
            v-model="jsonText"
            class="hs-json-area"
            spellcheck="false"
            placeholder="{ }"
          />

          <footer class="hs-json-footer">
            <button
              type="button"
              class="hs-jbtn hs-jbtn-primary"
              :disabled="Boolean(jsonError) || jsonSaving"
              @click="saveRawJson"
            >
              {{ jsonSaving ? "Saving..." : "Save & Hot-Reload" }}
            </button>
          </footer>
        </div>
      </template>

      <template #tab-bokeh>
        <HybridBokehPanel
          :vfx="vfxState"
          @update:vfx="vfxState = $event"
          @open-json="openJsonFileInTab('bokeh.json')"
        />
      </template>

      <template #tab-glitter>
        <HybridGlitterPanel
          :vfx="vfxState"
          @update:vfx="vfxState = $event"
          @open-json="openJsonFileInTab('glitter.json')"
        />
      </template>

      <template #tab-preview>
        <HybridPreviewPanel :char-dir="stats.charDir" />
      </template>
    </DevBonePicker>
  </div>
</template>

<style>
:root {
  --font-display: "Outfit", "Segoe UI Variable Display", "Segoe UI", sans-serif;
  --font-body: "IBM Plex Sans", "Segoe UI", system-ui, -apple-system, sans-serif;
  --st-bg: #090d14;
  --st-bar: #0b111b;
  --st-bar-rgb: 11, 17, 27;
  --st-panel: #0f1622;
  --st-panel-rgb: 15, 22, 34;
  --st-card-rgb: 15, 23, 42;
  --st-btn-rgb: 30, 41, 59;
  --st-btn-hover-rgb: 51, 65, 85;
  --st-border-rgb: 148, 163, 184;
  --st-accent: #128afa;
  --st-accent-rgb: 18, 138, 250;
  --st-accent-hi: #38bdf8;
  --st-accent-hi-rgb: 56, 189, 248;
  --st-accent-soft: #7dd3fc;
  --st-accent-pale: #bae6fd;
  --st-accent-bright: #e0f2fe;
  --st-primary: #2563eb;
  --st-primary-border: #3b82f6;
  --st-primary-hover: #1d4ed8;
  --st-jprimary: #128afa;
  --st-jprimary-hover: #0c74d4;
}

:root[data-studio-theme="plana"] {
  --st-bg: #0d0a16;
  --st-bar: #130f20;
  --st-bar-rgb: 19, 15, 32;
  --st-panel: #191329;
  --st-panel-rgb: 25, 19, 41;
  --st-card-rgb: 26, 20, 44;
  --st-btn-rgb: 42, 32, 66;
  --st-btn-hover-rgb: 62, 46, 92;
  --st-border-rgb: 196, 168, 224;
  --st-accent: #ec63b5;
  --st-accent-rgb: 236, 99, 181;
  --st-accent-hi: #f472b6;
  --st-accent-hi-rgb: 244, 114, 182;
  --st-accent-soft: #f9a8d4;
  --st-accent-pale: #fbcfe8;
  --st-accent-bright: #fdf2f8;
  --st-primary: #db2777;
  --st-primary-border: #f472b6;
  --st-primary-hover: #be185d;
  --st-jprimary: #db2777;
  --st-jprimary-hover: #be185d;
}

html,
body,
#app {
  margin: 0;
  padding: 0;
  width: 100%;
  height: 100%;
  overflow: hidden;
  background: var(--st-bg);
  color: #e2e8f0;
  font-family: var(--font-body);
  color-scheme: dark;
}

:focus-visible {
  outline: 2px solid var(--st-accent);
  outline-offset: 2px;
}

.dbp-val,
.hp-val {
  cursor: text;
  border-radius: 4px;
  padding: 1px 4px;
  transition: background-color 0.12s ease, color 0.12s ease;
}

.dbp-val:hover,
.hp-val:hover {
  background: rgba(var(--st-accent-rgb), 0.18);
  color: var(--st-accent-bright);
}

.inline-val-input {
  width: 58px;
  height: 20px;
  padding: 0 5px;
  box-sizing: border-box;
  border-radius: 4px;
  border: 1px solid var(--st-accent);
  background: var(--st-bar);
  color: #f8fafc;
  font: 500 11px/1 ui-monospace, "Cascadia Mono", Consolas, monospace;
  text-align: right;
  font-variant-numeric: tabular-nums;
  outline: none;
  box-shadow: 0 0 0 2px rgba(var(--st-accent-rgb), 0.25);
}
</style>

<style scoped>
.hs-root {
  position: fixed;
  inset: 0;
  background: var(--st-bg);
  overflow: hidden;
}

.hs-topbar {
  position: fixed;
  top: 0;
  left: 0;
  right: 0;
  height: 42px;
  z-index: 10010;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  padding: 0 10px;
  box-sizing: border-box;
  background: var(--st-bar);
  border-bottom: 1px solid rgba(var(--st-border-rgb), 0.18);
  user-select: none;
}

.hs-left,
.hs-right {
  display: flex;
  align-items: center;
  gap: 6px;
  min-width: 0;
}

.hs-badge {
  font-family: var(--font-display);
  font-size: 10px;
  font-weight: 700;
  letter-spacing: 0.08em;
  padding: 3px 7px;
  border-radius: 5px;
  color: var(--st-accent-soft);
  background: rgba(var(--st-accent-rgb), 0.16);
  border: 1px solid rgba(var(--st-accent-rgb), 0.38);
}

.hs-select {
  appearance: none;
  -webkit-appearance: none;
  color-scheme: dark;
  height: 28px;
  max-width: 240px;
  padding: 0 26px 0 10px;
  border-radius: 6px;
  border: 1px solid rgba(var(--st-border-rgb), 0.24);
  background-color: var(--st-panel);
  background-image: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='12' height='12' viewBox='0 0 24 24' fill='none' stroke='%2394a3b8' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'%3E%3Cpolyline points='6 9 12 15 18 9'/%3E%3C/svg%3E");
  background-repeat: no-repeat;
  background-position: right 8px center;
  color: #f1f5f9;
  font: 500 12px/1 var(--font-body);
  cursor: pointer;
  outline: none;
}

.hs-select:hover,
.hs-select:focus {
  border-color: var(--st-accent);
}

.hs-select option {
  background: var(--st-panel);
  color: #f1f5f9;
}

.hs-btn {
  height: 28px;
  padding: 0 10px;
  border-radius: 6px;
  border: 1px solid rgba(var(--st-border-rgb), 0.22);
  background: rgba(var(--st-btn-rgb), 0.72);
  color: #e2e8f0;
  font: 500 11.5px/1 var(--font-body);
  cursor: pointer;
  white-space: nowrap;
  transition: background-color 140ms ease, border-color 140ms ease;
}

.hs-btn:hover {
  background: rgba(var(--st-btn-hover-rgb), 0.85);
  border-color: rgba(var(--st-border-rgb), 0.42);
}

.hs-btn-primary {
  background: var(--st-primary);
  border-color: var(--st-primary-border);
  color: #ffffff;
}

.hs-btn-primary:hover {
  background: var(--st-primary-hover);
}

.hs-btn-live {
  background: #059669;
  border-color: #10b981;
  color: #ffffff;
}

.hs-btn-live:hover {
  background: #047857;
}

.hs-btn-on {
  background: rgba(var(--st-accent-rgb), 0.22);
  border-color: rgba(var(--st-accent-rgb), 0.55);
  color: var(--st-accent-pale);
}

.hs-fps {
  height: 26px;
  display: inline-flex;
  align-items: center;
  padding: 0 9px;
  border-radius: 6px;
  background: rgba(var(--st-panel-rgb), 0.9);
  border: 1px solid rgba(var(--st-border-rgb), 0.18);
  color: #cbd5e1;
  font: 500 11px/1 ui-monospace, SFMono-Regular, Consolas, monospace;
  white-space: nowrap;
}

.hs-json-wrap {
  flex: 1;
  min-height: 0;
  display: flex;
  flex-direction: column;
  gap: 8px;
  padding: 10px 12px;
  box-sizing: border-box;
}

.hs-json-bar {
  display: flex;
  align-items: center;
  gap: 6px;
}

.hs-json-select {
  flex: 1;
  appearance: none;
  -webkit-appearance: none;
  color-scheme: dark;
  height: 26px;
  padding: 0 24px 0 8px;
  border-radius: 5px;
  border: 1px solid rgba(var(--st-border-rgb), 0.24);
  background-color: var(--st-bar);
  background-image: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='11' height='11' viewBox='0 0 24 24' fill='none' stroke='%2394a3b8' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'%3E%3Cpolyline points='6 9 12 15 18 9'/%3E%3C/svg%3E");
  background-repeat: no-repeat;
  background-position: right 7px center;
  color: #f1f5f9;
  font: 500 11px/1 ui-monospace, SFMono-Regular, Consolas, monospace;
  outline: none;
}

.hs-json-select option {
  background: var(--st-panel);
  color: #f1f5f9;
}

.hs-json-valid {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  font: 500 11px/1.3 ui-monospace, SFMono-Regular, Consolas, monospace;
  padding: 4px 8px;
  border-radius: 5px;
  background: rgba(var(--st-panel-rgb), 0.72);
  border: 1px solid rgba(var(--st-border-rgb), 0.16);
}

.hs-json-valid.is-ok {
  color: #4ade80;
}

.hs-json-valid.is-err {
  color: #f87171;
}

.hs-json-status {
  color: var(--st-accent-soft);
  white-space: nowrap;
}

.hs-json-area {
  flex: 1;
  min-height: 0;
  width: 100%;
  resize: none;
  box-sizing: border-box;
  padding: 8px 10px;
  border-radius: 6px;
  border: 1px solid rgba(var(--st-border-rgb), 0.22);
  background: var(--st-bg);
  color: #e2e8f0;
  font: 400 11.5px/1.45 ui-monospace, SFMono-Regular, Consolas, monospace;
  outline: none;
  tab-size: 2;
}

.hs-json-area:focus {
  border-color: var(--st-accent);
}

.hs-json-footer {
  display: flex;
  gap: 8px;
}

.hs-jbtn {
  height: 26px;
  padding: 0 10px;
  border-radius: 5px;
  border: 1px solid rgba(var(--st-border-rgb), 0.24);
  background: rgba(var(--st-btn-rgb), 0.78);
  color: #e2e8f0;
  font: 500 11px/1 var(--font-body);
  cursor: pointer;
}

.hs-jbtn:hover:not(:disabled) {
  border-color: var(--st-accent);
  background: rgba(var(--st-accent-rgb), 0.16);
}

.hs-jbtn:disabled {
  opacity: 0.45;
  cursor: not-allowed;
}

.hs-jbtn-primary {
  flex: 1;
  background: var(--st-jprimary);
  border-color: var(--st-accent-hi);
  color: #ffffff;
}

.hs-jbtn-primary:hover:not(:disabled) {
  background: var(--st-jprimary-hover);
}

.hs-fx-hint {
  display: flex;
  flex-direction: column;
  gap: 10px;
  padding: 12px 6px;
  color: #cbd5e1;
  font-size: 12px;
}

.hs-fx-hint p {
  margin: 0;
  opacity: 0.85;
}

#ba-transition-root {
  position: fixed;
  inset: 0;
  z-index: 99999;
  pointer-events: none;
  visibility: hidden;
  overflow: hidden;
  user-select: none;
  -webkit-user-select: none;
  contain: strict;
}
#ba-transition-root.ba-active {
  visibility: visible;
  pointer-events: auto;
}
#ba-stage {
  position: absolute;
  inset: 0;
  transform-origin: 50% 50%;
  will-change: transform, opacity;
  overflow: hidden;
}
#ba-canvas {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  display: block;
}
#ba-slit-glow {
  position: absolute;
  inset: 0;
  pointer-events: none;
  opacity: 0;
  will-change: opacity;
  background: linear-gradient(180deg, rgba(146, 214, 255, 0.92) 0%, rgba(255, 255, 255, 1) 46%, rgba(235, 249, 255, 1) 54%, rgba(168, 224, 255, 0.92) 100%);
}
#ba-logo-layer {
  position: absolute;
  inset: 0;
  display: grid;
  place-items: center;
  pointer-events: none;
}
#ba-logo-wrap {
  width: min(47vh, 64vw);
  height: min(47vh, 64vw);
  transform-origin: 50% 50%;
  will-change: transform, opacity;
  opacity: 0;
  display: grid;
  place-items: center;
}
#ba-logo-svg {
  width: 100%;
  height: 100%;
  overflow: visible;
  display: block;
}
#ba-halo-group,
#ba-s-group {
  will-change: opacity;
}
</style>
