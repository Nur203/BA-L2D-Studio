<script setup>
import { ref, computed, watch, onUnmounted } from "vue";
import {
  devSetPreviewCrop,
  devCapturePreview,
  devGetPreviewStatus,
  devSavePreview,
  devDiscardPreview,
} from "./nativeBridge.js";

const props = defineProps({
  charDir: { type: String, default: "" },
});

const DURATION_PRESETS = [1.5, 2.5, 3.5];
const FPS_PRESETS = [
  { value: 15, label: "15 FPS (HD)" },
  { value: 30, label: "30 FPS (Smooth)" },
];

const mode = ref("photo"); // "photo" | "gif"
const fps = ref(15);
const duration = ref(2.5);
const capState = ref("idle"); // "idle" | "recording" | "encoding" | "ready" | "error"
const progress = ref(0);
const previewDataUrl = ref("");
const saving = ref(false);
const statusMsg = ref("");
const statusErr = ref(false);

let pollTimer = null;
let statusTimer = null;

const isBusy = computed(() => capState.value === "recording" || capState.value === "encoding");

const flashStatus = (msg, isError = false) => {
  clearTimeout(statusTimer);
  statusMsg.value = msg;
  statusErr.value = isError;
  if (msg) {
    statusTimer = setTimeout(() => {
      statusMsg.value = "";
      statusErr.value = false;
    }, 2600);
  }
};

const stopPoll = () => {
  if (pollTimer !== null) {
    clearTimeout(pollTimer);
    pollTimer = null;
  }
};

const pollStatus = async () => {
  stopPoll();
  const res = await devGetPreviewStatus(true);
  if (!res?.ok) {
    capState.value = "error";
    flashStatus(res?.error || "Failed to read capture status", true);
    return;
  }
  const st = res.state || "idle";
  capState.value = st;
  progress.value = Number(res.progress || 0);
  if (st === "recording" || st === "encoding") {
    pollTimer = setTimeout(pollStatus, st === "recording" ? 80 : 140);
  } else if (st === "ready") {
    previewDataUrl.value = res.dataUrl || "";
  } else if (st === "error") {
    flashStatus(res.error || "Capture failed", true);
  }
};

const startCapture = async () => {
  if (isBusy.value) return;
  flashStatus("");
  previewDataUrl.value = "";
  progress.value = 0;
  capState.value = "recording";
  const res = await devCapturePreview({
    mode: mode.value,
    fps: fps.value,
    duration: duration.value,
  });
  if (!res?.ok) {
    capState.value = "error";
    flashStatus(res?.error || "Capture failed", true);
    return;
  }
  pollTimer = setTimeout(pollStatus, 80);
};

const onRetake = async () => {
  stopPoll();
  previewDataUrl.value = "";
  progress.value = 0;
  capState.value = "idle";
  flashStatus("");
  await devDiscardPreview();
};

const onResetCrop = async () => {
  await devSetPreviewCrop({ active: true, reset: true });
};

const onSave = async () => {
  if (saving.value || capState.value !== "ready") return;
  saving.value = true;
  try {
    const res = await devSavePreview();
    if (res?.ok) {
      flashStatus(`Saved ${res.file || "preview"}`);
    } else {
      flashStatus(res?.error || "Save failed", true);
    }
  } finally {
    saving.value = false;
  }
};

watch(
  () => props.charDir,
  () => {
    stopPoll();
    previewDataUrl.value = "";
    progress.value = 0;
    capState.value = "idle";
    flashStatus("");
  },
);

onUnmounted(() => {
  stopPoll();
  clearTimeout(statusTimer);
});
</script>

<template>
  <div class="hp-wrap">
    <section class="hp-card">
      <div class="hp-head">
        <span>Capture Mode (1:1)</span>
        <button
          type="button"
          class="hp-btn"
          :disabled="isBusy"
          title="Center and reset 1:1 crop frame"
          @click="onResetCrop"
        >
          Reset Crop
        </button>
      </div>

      <div class="hp-grid">
        <button
          type="button"
          class="hp-btn"
          :class="{ 'is-on': mode === 'photo' }"
          :disabled="isBusy"
          @click="mode = 'photo'"
        >
          Photo (JPG)
        </button>
        <button
          type="button"
          class="hp-btn"
          :class="{ 'is-on': mode === 'gif' }"
          :disabled="isBusy"
          @click="mode = 'gif'"
        >
          Animated (GIF)
        </button>
      </div>

      <div v-if="mode === 'gif'" class="hp-grid">
        <button
          v-for="f in FPS_PRESETS"
          :key="f.value"
          type="button"
          class="hp-btn"
          :class="{ 'is-on': fps === f.value }"
          :disabled="isBusy"
          @click="fps = f.value"
        >
          {{ f.label }}
        </button>
      </div>

      <div v-if="mode === 'gif'" class="hp-row pv-dur-row">
        <span class="pv-label">Duration</span>
        <button
          v-for="d in DURATION_PRESETS"
          :key="d"
          type="button"
          class="hp-btn"
          :class="{ 'is-on': duration === d }"
          :disabled="isBusy"
          @click="duration = d"
        >
          {{ d }}s
        </button>
      </div>

      <p class="pv-hint">
        Drag box to move · Drag corners or scroll wheel to resize
      </p>

      <div v-if="capState === 'idle' || capState === 'error'" class="hp-row">
        <button
          type="button"
          class="hp-btn hp-btn-primary pv-full"
          @click="startCapture"
        >
          {{ mode === "photo" ? "Capture Photo" : "Record Animation" }}
        </button>
      </div>

      <div v-else-if="isBusy" class="pv-busy">
        <div class="pv-busy-head">
          <span>{{ capState === "recording" ? "Recording..." : "Encoding..." }}</span>
          <span v-if="capState === 'recording'">{{ Math.round(progress * 100) }}%</span>
        </div>
        <div class="pv-bar">
          <div
            class="pv-bar-fill"
            :class="{ 'is-indeterminate': capState === 'encoding' }"
            :style="capState === 'recording' ? { width: `${Math.round(progress * 100)}%` } : undefined"
          />
        </div>
        <button type="button" class="hp-btn pv-full" @click="onRetake">
          Cancel
        </button>
      </div>
    </section>

    <section v-if="capState === 'ready' && previewDataUrl" class="hp-card">
      <div class="hp-head">
        <span>Preview</span>
      </div>

      <div class="pv-frame">
        <img :src="previewDataUrl" alt="Captured 1:1 preview" class="pv-img" />
      </div>

      <div class="hp-grid">
        <button
          type="button"
          class="hp-btn"
          :disabled="saving"
          @click="onRetake"
        >
          Retake
        </button>
        <button
          type="button"
          class="hp-btn hp-btn-primary"
          :disabled="saving"
          @click="onSave"
        >
          {{ saving ? "Saving..." : "Save" }}
        </button>
      </div>
    </section>

    <div v-if="statusMsg" class="pv-status" :class="{ 'is-err': statusErr }">
      {{ statusMsg }}
    </div>
  </div>
</template>

<style scoped>
@import "./hybridPanel.css";

.pv-dur-row {
  justify-content: flex-start;
}

.pv-label {
  font-size: 11px;
  color: #94a3b8;
  margin-right: 4px;
}

.pv-hint {
  margin: 0;
  font-size: 10px;
  line-height: 1.4;
  color: #94a3b8;
}

.pv-full {
  width: 100%;
  height: 28px;
}

.pv-busy {
  display: flex;
  flex-direction: column;
  gap: 6px;
}

.pv-busy-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 11px;
  color: var(--st-accent-soft, #7dd3fc);
}

.pv-bar {
  width: 100%;
  height: 6px;
  border-radius: 99px;
  background: rgba(148, 163, 184, 0.18);
  overflow: hidden;
}

.pv-bar-fill {
  height: 100%;
  border-radius: 99px;
  background: var(--st-accent, #128afa);
  transition: width 80ms linear;
}

.pv-bar-fill.is-indeterminate {
  width: 45%;
  animation: pv-slide 1s ease-in-out infinite alternate;
}

@keyframes pv-slide {
  from {
    transform: translateX(0%);
  }
  to {
    transform: translateX(125%);
  }
}

.pv-frame {
  width: 100%;
  aspect-ratio: 1 / 1;
  border-radius: 6px;
  overflow: hidden;
  border: 1px solid rgba(var(--st-border-rgb, 148, 163, 184), 0.28);
  background: #05080f;
}

.pv-img {
  display: block;
  width: 100%;
  height: 100%;
  object-fit: cover;
}

.pv-status {
  padding: 6px 8px;
  border-radius: 5px;
  font-size: 11px;
  color: var(--st-accent-bright, #e0f2fe);
  background: rgba(var(--st-accent-hi-rgb, 56, 189, 248), 0.16);
  border: 1px solid rgba(var(--st-accent-hi-rgb, 56, 189, 248), 0.45);
  text-align: center;
}

.pv-status.is-err {
  color: #fca5a5;
  background: rgba(239, 68, 68, 0.16);
  border-color: rgba(239, 68, 68, 0.5);
}
</style>
