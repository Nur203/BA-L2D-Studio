<script setup>
import { ref, computed, onUnmounted } from "vue";
import { devSetVfx, devSetVfxQueued } from "./nativeBridge.js";
import "./hybridPanel.css";

const PHASES = [
  { id: -1, label: "Live" },
  { id: 0, label: "Before" },
  { id: 1, label: "During" },
  { id: 2, label: "After" },
];
const LAYERS = [
  { id: 0, label: "Layer 0 (Large)" },
  { id: 1, label: "Layer 1 (Small)" },
];

const props = defineProps({ vfx: { type: Object, default: null } });
const emit = defineEmits(["update:vfx", "open-json"]);

const activeLayer = ref(0);
const status = ref("");
const statusErr = ref(false);
let statusTimer = null;

const flash = (msg, isErr = false) => {
  clearTimeout(statusTimer);
  status.value = msg;
  statusErr.value = isErr;
  statusTimer = setTimeout(() => { status.value = ""; }, 2400);
};
onUnmounted(() => { clearTimeout(statusTimer); });

const b = computed(() => props.vfx?.bokeh || {});
const ed = computed(() => props.vfx?.edit || {});
const editPhase = computed(() => Math.max(0, Math.min(2, Number(ed.value.phase ?? 0))));
const phaseLock = computed(() => Number(b.value.phaseLock ?? -1));
const cfg = computed(() => b.value.layers?.[activeLayer.value]?.[editPhase.value] || {});
const maskCount = computed(() => b.value.maskValidCounts?.[editPhase.value] ?? 0);
const manualCount = computed(() => b.value.manualCounts?.[editPhase.value] ?? 0);

const rgbToHex = (arr) => {
  if (!Array.isArray(arr) || arr.length < 3) return "#f8f4ee";
  const h = (v) => Math.max(0, Math.min(255, Math.round(Number(v) * 255))).toString(16).padStart(2, "0");
  return `#${h(arr[0])}${h(arr[1])}${h(arr[2])}`;
};
const hexToRgb = (hex) => {
  const s = String(hex || "").replace(/^#/, "");
  if (s.length !== 6) return [1, 1, 1];
  return [parseInt(s.slice(0, 2), 16) / 255, parseInt(s.slice(2, 4), 16) / 255, parseInt(s.slice(4, 6), 16) / 255];
};
const colorHex = computed(() => rgbToHex(b.value.color));

const applyOptimistic = (patch) => {
  if (!props.vfx || typeof props.vfx !== "object") return;
  const curBokeh = props.vfx.bokeh || {};
  const curEdit = props.vfx.edit || {};
  const nextBokeh = { ...curBokeh };
  const nextEdit = { ...curEdit };
  if (typeof patch.opacity === "number") nextBokeh.opacity = patch.opacity;
  if (typeof patch.crossLayerMinDist === "number") nextBokeh.crossLayerMinDist = patch.crossLayerMinDist;
  if (typeof patch.brushRadius === "number") nextEdit.brushRadius = patch.brushRadius;
  if (patch.cfg && typeof patch.cfg === "object" && Array.isArray(curBokeh.layers)) {
    const layers = curBokeh.layers.map((l) => (Array.isArray(l) ? [...l] : l));
    const li = activeLayer.value;
    const pi = editPhase.value;
    if (Array.isArray(layers[li])) {
      layers[li][pi] = { ...(layers[li][pi] || {}), ...patch.cfg };
    }
    nextBokeh.layers = layers;
  }
  emit("update:vfx", { ...props.vfx, bokeh: nextBokeh, edit: nextEdit });
};

const send = async (patch, okMsg = "") => {
  const isSliderPatch = !okMsg && (
    typeof patch.opacity === "number" ||
    typeof patch.brushRadius === "number" ||
    typeof patch.crossLayerMinDist === "number" ||
    (patch.cfg && typeof patch.cfg === "object")
  );
  if (isSliderPatch) {
    applyOptimistic(patch);
    devSetVfxQueued(
      { target: "bokeh", mode: "bokeh", phase: editPhase.value, layer: activeLayer.value, ...patch },
      (res) => {
        if (res?.ok) emit("update:vfx", res);
        else if (res?.error) flash(res.error, true);
      },
    );
    return;
  }
  const res = await devSetVfx({ target: "bokeh", mode: "bokeh", phase: editPhase.value, layer: activeLayer.value, ...patch });
  if (res?.ok) {
    emit("update:vfx", res);
    if (okMsg) flash(okMsg);
  } else if (res?.error) {
    flash(res.error, true);
  }
};

const selectPhase = (id) => {
  if (id < 0) send({ phaseLock: -1 });
  else send({ phase: id, phaseLock: id });
};

const selectLayer = (id) => {
  activeLayer.value = id;
  send({ manualLayer: id });
};

const toggleBrush = (erase) => {
  const active = Boolean(ed.value.brushActive && Boolean(ed.value.brushErase) === erase);
  send({ brushActive: !active, brushErase: erase, maskVisible: !active ? true : Boolean(ed.value.maskVisible), manualMode: false });
};

const patchCfg = (patch) => send({ cfg: patch });
</script>

<template>
  <div class="hp-wrap">
    <div class="hp-card">
      <div class="hp-head">
        <span>Bokeh Master</span>
        <button type="button" class="hp-btn" @click="emit('open-json')">{ } JSON</button>
      </div>
      <div class="hp-row">
        <button type="button" class="hp-btn" :class="{ 'is-on': b.enabled }" @click="send({ enabled: !b.enabled })">
          Bokeh: {{ b.enabled ? "ON" : "OFF" }}
        </button>
        <button type="button" class="hp-btn" :class="{ 'is-warn': b.freeze }" @click="send({ freeze: !b.freeze })">
          Freeze: {{ b.freeze ? "ON" : "OFF" }}
        </button>
        <button type="button" class="hp-btn" @click="send({ seed: Math.floor(Math.random() * 90000) + 1000 })">
          New Seed
        </button>
        <button type="button" class="hp-btn" @click="send({ action: 'rebuild' }, 'Rebuilt bokeh')">Rebuild</button>
      </div>
      <label class="hp-field">
        <div class="hp-field-top"><span>Global Opacity</span><span class="hp-val">{{ Number(b.opacity ?? 1).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0" max="1" step="0.01" :value="b.opacity ?? 1" @input="send({ opacity: Number($event.target.value) })" />
      </label>
      <div class="hp-row-nowrap">
        <span>Seed</span>
        <input class="hp-num" type="number" min="1" :value="b.seed ?? 2026" @change="send({ seed: Number($event.target.value) || 2026 })" />
        <span style="margin-left:auto;">Color</span>
        <input class="hp-color" type="color" :value="colorHex" @input="send({ color: hexToRgb($event.target.value) })" />
      </div>
    </div>

    <div class="hp-card">
      <div class="hp-head">
        <span>Phase &amp; Mask Brush</span>
        <span class="hp-pill">{{ maskCount }} cells</span>
      </div>
      <div class="hp-row">
        <button
          v-for="p in PHASES"
          :key="p.id"
          type="button"
          class="hp-btn hp-flex1"
          :class="{ 'is-on': phaseLock === p.id }"
          @click="selectPhase(p.id)"
        >
          {{ p.label }}
        </button>
      </div>
      <div class="hp-row">
        <button type="button" class="hp-btn" :class="{ 'is-on': ed.maskVisible }" @click="send({ maskVisible: !ed.maskVisible })">
          Mask: {{ ed.maskVisible ? "ON" : "OFF" }}
        </button>
        <button type="button" class="hp-btn" :class="{ 'is-danger': ed.brushActive && !ed.brushErase }" @click="toggleBrush(false)">
          Paint
        </button>
        <button type="button" class="hp-btn" :class="{ 'is-on': ed.brushActive && ed.brushErase }" @click="toggleBrush(true)">
          Erase
        </button>
      </div>
      <label class="hp-field">
        <div class="hp-field-top"><span>Brush Size (grid)</span><span class="hp-val">{{ Number(ed.brushRadius ?? 6).toFixed(0) }}</span></div>
        <input class="hp-slider" type="range" min="1" max="45" step="1" :value="ed.brushRadius ?? 6" @input="send({ brushRadius: Number($event.target.value) })" />
      </label>
      <div class="hp-row">
        <button type="button" class="hp-btn" @click="send({ action: 'copyMaskAll' }, 'Copied mask to all phases')">Copy All</button>
        <button type="button" class="hp-btn" @click="send({ action: 'resetMask' }, 'Reset mask')">Reset</button>
        <button type="button" class="hp-btn" @click="send({ action: 'clearMask' }, 'Cleared mask')">Clear</button>
        <button type="button" class="hp-btn hp-btn-primary" @click="send({ action: 'saveMaskPng' }, 'Saved mask PNG')">Save PNG</button>
      </div>
    </div>

    <div class="hp-card">
      <div class="hp-head">
        <span>Manual &amp; Clearance</span>
        <span class="hp-pill">manual: {{ manualCount }}</span>
      </div>
      <div class="hp-row">
        <button
          type="button"
          class="hp-btn"
          :class="{ 'is-on': ed.manualMode }"
          title="Left-click adds manual bokeh, right-click deletes nearest"
          @click="send({ manualMode: !ed.manualMode, manualLayer: activeLayer, brushActive: false })"
        >
          Manual Place: {{ ed.manualMode ? "ON" : "OFF" }}
        </button>
        <button type="button" class="hp-btn" :class="{ 'is-on': ed.showClearance }" @click="send({ showClearance: !ed.showClearance })">
          Clearance: {{ ed.showClearance ? "ON" : "OFF" }}
        </button>
        <button type="button" class="hp-btn" @click="send({ action: 'clearManual' }, 'Cleared manual points')">Clear Manual</button>
      </div>
    </div>

    <div class="hp-card">
      <div class="hp-head"><span>Layer Parameters</span></div>
      <div class="hp-row">
        <button
          v-for="l in LAYERS"
          :key="l.id"
          type="button"
          class="hp-btn hp-flex1"
          :class="{ 'is-on': activeLayer === l.id }"
          @click="selectLayer(l.id)"
        >
          {{ l.label }}
        </button>
      </div>
      <div class="hp-row">
        <button type="button" class="hp-btn" :class="{ 'is-on': cfg.isGradient }" @click="patchCfg({ isGradient: !cfg.isGradient })">
          Shape: {{ cfg.isGradient ? "Gradient" : "Solid" }}
        </button>
        <button type="button" class="hp-btn" @click="send({ action: 'resetSpacing' }, 'Reset spacing')">Reset Spacing</button>
        <button type="button" class="hp-btn" @click="send({ action: 'resetPhase' }, 'Reset phase')">Reset Phase</button>
      </div>

      <label class="hp-field">
        <div class="hp-field-top"><span>Count</span><span class="hp-val">{{ cfg.count ?? 0 }}</span></div>
        <input class="hp-slider" type="range" min="0" max="60" step="1" :value="cfg.count ?? 0" @input="patchCfg({ count: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Size Scale</span><span class="hp-val">{{ Number(cfg.sizeScale ?? 1).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0.2" max="2.5" step="0.05" :value="cfg.sizeScale ?? 1" @input="patchCfg({ sizeScale: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Opacity</span><span class="hp-val">{{ Number(cfg.opacity ?? 1).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0" max="2" step="0.02" :value="cfg.opacity ?? 1" @input="patchCfg({ opacity: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Opacity Scale</span><span class="hp-val">{{ Number(cfg.opacityScale ?? 1).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0" max="2.5" step="0.05" :value="cfg.opacityScale ?? 1" @input="patchCfg({ opacityScale: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Edge Softness</span><span class="hp-val">{{ Number(cfg.edgeSoftness ?? 1).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0.05" max="2.5" step="0.05" :value="cfg.edgeSoftness ?? 1" @input="patchCfg({ edgeSoftness: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Ring Center</span><span class="hp-val">{{ Number(cfg.ringCenter ?? 0.22).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0" max="1" step="0.02" :value="cfg.ringCenter ?? 0.22" @input="patchCfg({ ringCenter: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Ring Falloff</span><span class="hp-val">{{ Number(cfg.ringFalloff ?? 1).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0.2" max="4" step="0.05" :value="cfg.ringFalloff ?? 1" @input="patchCfg({ ringFalloff: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Min Spacing</span><span class="hp-val">{{ Number(cfg.minSpacingRatio ?? 0.55).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0" max="1.6" step="0.05" :value="cfg.minSpacingRatio ?? 0.55" @input="patchCfg({ minSpacingRatio: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Cross-Layer Min Dist</span><span class="hp-val">{{ Number(b.crossLayerMinDist ?? 0.75).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0" max="1.6" step="0.05" :value="b.crossLayerMinDist ?? 0.75" @input="send({ crossLayerMinDist: Number($event.target.value) })" />
      </label>
    </div>

    <div class="hp-row-nowrap">
      <button type="button" class="hp-btn hp-btn-primary hp-flex1" @click="send({ action: 'saveVfxJson' }, 'Saved bokeh.json!')">
        Save bokeh.json
      </button>
    </div>
    <div v-if="status" class="hp-status" :class="{ 'is-err': statusErr }">{{ status }}</div>
  </div>
</template>
