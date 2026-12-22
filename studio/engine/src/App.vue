<script setup>
import { ref, onMounted } from "vue";
import SpineCanvas from "@/SpineCanvas.vue";
import { loadJsonCached } from "@/js/effectUtils.js";

const currentPlay = ref(null);

onMounted(async () => {
  try {
    const infoData = await loadJsonCached("./info.json");
    const sidList = Object.keys(infoData);
    const activeSid = sidList[0] || "default";
    const charInfo = infoData[activeSid] || {};
    currentPlay.value = {
      sid: activeSid,
      resourceId: charInfo.resourceId || charInfo.sid || "",
      voice: charInfo.voice || charInfo.resourceId || charInfo.sid || "",
    };
  } catch (err) {
    console.error("Gagal memuat info.json:", err);
  }
});
</script>

<template>
  <SpineCanvas :currentPlay="currentPlay" />
</template>

<style>
@font-face {
  font-family: "Noto Sans";
  font-style: normal;
  font-display: swap;
  font-weight: 500;
  src: url("@fontsource/noto-sans/files/noto-sans-latin-500-normal.woff2")
    format("woff2");
}

html,
body,
#app {
  width: 100%;
  height: 100%;
  margin: 0;
  padding: 0;
  overflow: hidden;
  background-color: #000011;
}
</style>
