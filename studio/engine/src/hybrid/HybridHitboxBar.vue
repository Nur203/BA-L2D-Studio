<script setup>
import { ref, computed, watch, onUnmounted } from "vue";
import { devReadJson, devSaveJson, devSetHitbox, devSetHitboxQueued, devSetHitboxOverlay } from "./nativeBridge.js";
import "./hybridPanel.css";

const SLOTS = [
  { key: "pat1", infoKey: "pat1Bounds", label: "PAT 1", color: "#2ed96b" },
  { key: "pat2", infoKey: "pat2Bounds", label: "PAT 2", color: "#22d3ee" },
  { key: "talk", infoKey: "talkBounds", label: "TALK", color: "#f5ad29" },
  { key: "talk2", infoKey: "talk2Bounds", label: "TALK 2", color: "#fa853d" },
  { key: "look", infoKey: "lookBounds", label: "LOOK", color: "#59a6fa" },
  { key: "cheek", infoKey: "cheekBounds", label: "CHEEK", color: "#f570b5" },
];

const props = defineProps({
  state: { type: Object, required: true },
  charSid: { type: String, default: "default" },
});
const emit = defineEmits(["toggle", "refresh", "saved"]);

const status = ref("");
const statusErr = ref(false);
const saving = ref(false);
let statusTimer = null;

const flash = (msg, isErr = false) => {
  clearTimeout(statusTimer);
  status.value = msg;
  statusErr.value = isErr;
  statusTimer = setTimeout(() => { status.value = ""; }, 2200);
};
onUnmounted(() => { clearTimeout(statusTimer); });

const isOn = computed(() => Boolean(props.state?.showHitboxOverlay && props.state?.hitboxEditMode));
const visibleSlots = computed(() => {
  const map = props.state?.hitboxes || {};
  const withBounds = SLOTS.filter((s) => Boolean(map[s.key]?.valid));
  if (withBounds.length > 0) return withBounds;
  const withBones = SLOTS.filter((s) => Boolean(map[s.key]?.bone));
  return withBones.length > 0 ? withBones : SLOTS;
});
const activeKey = computed(() => {
  const k = props.state?.selectedHitbox;
  if (visibleSlots.value.some((s) => s.key === k)) return k;
  return visibleSlots.value[0]?.key || "pat1";
});
const localOverrides = ref({});
watch(activeKey, () => { localOverrides.value = {}; });
const activeHb = computed(() => {
  const h = props.state?.hitboxes?.[activeKey.value] || { valid: false, hw: 0.06, hh: 0.05, ox: 0, oy: 0, rot: 0, bone: "" };
  const ov = localOverrides.value[activeKey.value];
  return ov ? { ...h, ...ov } : h;
});
const degText = computed(() => `${Math.round(((activeHb.value.rot || 0) * 180) / Math.PI)}°`);

const selectSlot = async (key) => {
  localOverrides.value = {};
  await devSetHitboxOverlay({ show: true, editMode: true, selected: key });
  emit("refresh");
};

const updateField = (field, raw) => {
  const val = Number(raw);
  if (!Number.isFinite(val)) return;
  const k = activeKey.value;
  localOverrides.value = { ...localOverrides.value, [k]: { ...(localOverrides.value[k] || {}), [field]: val } };
  devSetHitboxQueued({ key: k, [field]: val }, () => {
    const next = { ...localOverrides.value };
    delete next[k];
    localOverrides.value = next;
    emit("refresh");
  });
};

const resetActive = async () => {
  await devSetHitbox({ key: activeKey.value, clear: true });
  emit("refresh");
  flash(`Reset ${activeKey.value}`);
};

const saveHitboxesToInfo = async () => {
  if (saving.value) return;
  saving.value = true;
  try {
    const rd = await devReadJson("info.json");
    let doc = {};
    if (rd?.ok && rd.exists && rd.content) {
      try { doc = JSON.parse(rd.content); } catch (_) { doc = {}; }
    }
    if (!doc || typeof doc !== "object" || Array.isArray(doc)) doc = {};
    const sid = props.charSid || "default";
    const key = doc[sid] ? sid : (doc.default ? "default" : sid);
    const entry = doc[key] && typeof doc[key] === "object" ? { ...doc[key] } : {};
    const map = props.state?.hitboxes || {};
    for (const s of SLOTS) {
      const h = map[s.key];
      if (h?.valid) {
        entry[s.infoKey] = [
          Number(Number(h.hw).toFixed(4)),
          Number(Number(h.hh).toFixed(4)),
          Number(Number(h.ox).toFixed(4)),
          Number(Number(h.oy).toFixed(4)),
          Number(Number(h.rot).toFixed(4)),
        ];
      } else if (h && !h.valid && s.infoKey in entry) {
        delete entry[s.infoKey];
      }
    }
    doc[key] = entry;
    const res = await devSaveJson("info.json", doc, true);
    if (res.ok) {
      flash("Saved hitboxes → info.json");
      emit("saved");
    } else {
      flash(`Save failed: ${res.error || "error"}`, true);
    }
  } finally {
    saving.value = false;
  }
};
</script>

<template>
  <div class="hp-card" style="margin-top: 6px;">
    <div class="hp-row-nowrap" style="justify-content: space-between;">
      <button
        type="button"
        class="hp-btn"
        :class="{ 'is-on': isOn }"
        title="Toggle Interactive Hitbox Editor (Alt+H)"
        @click="emit('toggle')"
      >
        Hitbox Edit (Alt+H): {{ isOn ? "ON" : "OFF" }}
      </button>
      <span v-if="isOn && activeHb.bone" class="hp-pill">{{ activeHb.bone }}</span>
    </div>

    <template v-if="isOn">
      <div class="hp-row">
        <button
          v-for="s in visibleSlots"
          :key="s.key"
          type="button"
          class="hp-btn"
          :class="{ 'is-on': activeKey === s.key }"
          @click="selectSlot(s.key)"
        >
          {{ s.label }}
        </button>
      </div>

      <div class="hp-grid">
        <label class="hp-field">
          <div class="hp-field-top"><span>Half W</span><span class="hp-val">{{ Number(activeHb.hw).toFixed(3) }}</span></div>
          <input class="hp-slider" type="range" min="0.01" max="0.5" step="0.002" :value="activeHb.hw" @input="updateField('hw', $event.target.value)" />
        </label>
        <label class="hp-field">
          <div class="hp-field-top"><span>Half H</span><span class="hp-val">{{ Number(activeHb.hh).toFixed(3) }}</span></div>
          <input class="hp-slider" type="range" min="0.01" max="0.5" step="0.002" :value="activeHb.hh" @input="updateField('hh', $event.target.value)" />
        </label>
        <label class="hp-field">
          <div class="hp-field-top"><span>Offset X</span><span class="hp-val">{{ Number(activeHb.ox).toFixed(3) }}</span></div>
          <input class="hp-slider" type="range" min="-0.5" max="0.5" step="0.002" :value="activeHb.ox" @input="updateField('ox', $event.target.value)" />
        </label>
        <label class="hp-field">
          <div class="hp-field-top"><span>Offset Y</span><span class="hp-val">{{ Number(activeHb.oy).toFixed(3) }}</span></div>
          <input class="hp-slider" type="range" min="-0.5" max="0.5" step="0.002" :value="activeHb.oy" @input="updateField('oy', $event.target.value)" />
        </label>
      </div>

      <label class="hp-field">
        <div class="hp-field-top">
          <span>Rotation</span>
          <span class="hp-val">{{ Number(activeHb.rot).toFixed(3) }} rad ({{ degText }})</span>
        </div>
        <input class="hp-slider" type="range" min="-3.1416" max="3.1416" step="0.01" :value="activeHb.rot" @input="updateField('rot', $event.target.value)" />
      </label>

      <div class="hp-row-nowrap">
        <button type="button" class="hp-btn" @click="resetActive">Reset</button>
        <button type="button" class="hp-btn hp-btn-primary hp-flex1" :disabled="saving" @click="saveHitboxesToInfo">
          {{ saving ? "Saving..." : "Save info.json" }}
        </button>
      </div>
      <div v-if="status" class="hp-status" :class="{ 'is-err': statusErr }">{{ status }}</div>
    </template>
  </div>
</template>
