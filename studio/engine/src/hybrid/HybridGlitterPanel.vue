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

const props = defineProps({ vfx: { type: Object, default: null } });
const emit = defineEmits(["update:vfx", "open-json"]);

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

const g = computed(() => props.vfx?.glitter || {});
const ed = computed(() => props.vfx?.edit || {});
const editPhase = computed(() => Math.max(0, Math.min(2, Number(ed.value.phase ?? 0))));
const phaseLock = computed(() => Number(g.value.phaseLock ?? -1));
const cfg = computed(() => g.value.phases?.[editPhase.value] || {});
const maskCount = computed(() => g.value.maskValidCounts?.[editPhase.value] ?? 0);

const rgbToHex = (arr) => {
  if (!Array.isArray(arr) || arr.length < 3) return "#fff8e8";
  const h = (v) => Math.max(0, Math.min(255, Math.round(Number(v) * 255))).toString(16).padStart(2, "0");
  return `#${h(arr[0])}${h(arr[1])}${h(arr[2])}`;
};
const hexToRgb = (hex) => {
  const s = String(hex || "").replace(/^#/, "");
  if (s.length !== 6) return [1, 1, 1];
  return [parseInt(s.slice(0, 2), 16) / 255, parseInt(s.slice(2, 4), 16) / 255, parseInt(s.slice(4, 6), 16) / 255];
};
const colorHex = computed(() => rgbToHex(g.value.color));

const applyOptimistic = (patch) => {
  if (!props.vfx || typeof props.vfx !== "object") return;
  const curGlitter = props.vfx.glitter || {};
  const curEdit = props.vfx.edit || {};
  const nextGlitter = { ...curGlitter };
  const nextEdit = { ...curEdit };
  if (typeof patch.opacity === "number") nextGlitter.opacity = patch.opacity;
  if (typeof patch.brushRadius === "number") nextEdit.brushRadius = patch.brushRadius;
  if (patch.cfg && typeof patch.cfg === "object" && Array.isArray(curGlitter.phases)) {
    const phases = [...curGlitter.phases];
    const pi = editPhase.value;
    phases[pi] = { ...(phases[pi] || {}), ...patch.cfg };
    nextGlitter.phases = phases;
  }
  emit("update:vfx", { ...props.vfx, glitter: nextGlitter, edit: nextEdit });
};

const send = async (patch, okMsg = "") => {
  const isSliderPatch = !okMsg && (
    typeof patch.opacity === "number" ||
    typeof patch.brushRadius === "number" ||
    (patch.cfg && typeof patch.cfg === "object")
  );
  if (isSliderPatch) {
    applyOptimistic(patch);
    devSetVfxQueued(
      { target: "glitter", mode: "glitter", phase: editPhase.value, ...patch },
      (res) => {
        if (res?.ok) emit("update:vfx", res);
        else if (res?.error) flash(res.error, true);
      },
    );
    return;
  }
  const res = await devSetVfx({ target: "glitter", mode: "glitter", phase: editPhase.value, ...patch });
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
        <span>Glitter Master</span>
        <button type="button" class="hp-btn" @click="emit('open-json')">{ } JSON</button>
      </div>
      <div class="hp-row">
        <button type="button" class="hp-btn" :class="{ 'is-on': g.enabled }" @click="send({ enabled: !g.enabled })">
          Glitter: {{ g.enabled ? "ON" : "OFF" }}
        </button>
        <button type="button" class="hp-btn" :class="{ 'is-warn': g.freeze }" @click="send({ freeze: !g.freeze })">
          Freeze: {{ g.freeze ? "ON" : "OFF" }}
        </button>
        <button type="button" class="hp-btn" @click="send({ seed: Math.floor(Math.random() * 90000) + 1000 })">
          New Seed
        </button>
        <button type="button" class="hp-btn" @click="send({ action: 'rebuild' }, 'Rebuilt glitter')">Rebuild</button>
      </div>
      <label class="hp-field">
        <div class="hp-field-top"><span>Global Opacity</span><span class="hp-val">{{ Number(g.opacity ?? 1).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0" max="1" step="0.01" :value="g.opacity ?? 1" @input="send({ opacity: Number($event.target.value) })" />
      </label>
      <div class="hp-row-nowrap">
        <span>Seed</span>
        <input class="hp-num" type="number" min="1" :value="g.seed ?? 4049" @change="send({ seed: Number($event.target.value) || 4049 })" />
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
        <span>Phase Parameters</span>
        <button type="button" class="hp-btn" @click="send({ action: 'resetPhase' }, 'Reset glitter phase')">Reset Phase</button>
      </div>
      <div class="hp-row">
        <button type="button" class="hp-btn" :class="{ 'is-on': cfg.enabled }" @click="patchCfg({ enabled: !cfg.enabled })">
          Phase Enabled: {{ cfg.enabled ? "ON" : "OFF" }}
        </button>
      </div>
      <label class="hp-field">
        <div class="hp-field-top"><span>Count</span><span class="hp-val">{{ cfg.count ?? 0 }}</span></div>
        <input class="hp-slider" type="range" min="0" max="180" step="1" :value="cfg.count ?? 0" @input="patchCfg({ count: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Min Size</span><span class="hp-val">{{ Number(cfg.minSize ?? 1.5).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0.5" max="12" step="0.1" :value="cfg.minSize ?? 1.5" @input="patchCfg({ minSize: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Max Size</span><span class="hp-val">{{ Number(cfg.maxSize ?? 4.2).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0.5" max="18" step="0.1" :value="cfg.maxSize ?? 4.2" @input="patchCfg({ maxSize: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Opacity</span><span class="hp-val">{{ Number(cfg.opacity ?? 0.72).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0" max="1.5" step="0.02" :value="cfg.opacity ?? 0.72" @input="patchCfg({ opacity: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Speed</span><span class="hp-val">{{ Number(cfg.speed ?? 0.008).toFixed(4) }}</span></div>
        <input class="hp-slider" type="range" min="0" max="0.06" step="0.001" :value="cfg.speed ?? 0.008" @input="patchCfg({ speed: Number($event.target.value) })" />
      </label>
      <label class="hp-field">
        <div class="hp-field-top"><span>Twinkle Speed</span><span class="hp-val">{{ Number(cfg.twinkleSpeed ?? 2.2).toFixed(2) }}</span></div>
        <input class="hp-slider" type="range" min="0.1" max="10" step="0.1" :value="cfg.twinkleSpeed ?? 2.2" @input="patchCfg({ twinkleSpeed: Number($event.target.value) })" />
      </label>
    </div>

    <div class="hp-row-nowrap">
      <button type="button" class="hp-btn hp-btn-primary hp-flex1" @click="send({ action: 'saveVfxJson' }, 'Saved glitter.json!')">
        Save glitter.json
      </button>
    </div>
    <div v-if="status" class="hp-status" :class="{ 'is-err': statusErr }">{{ status }}</div>
  </div>
</template>
