import { createApp } from "vue";
import { installHybridFetchBridge } from "./nativeBridge.js";
import HybridStudioShell from "./HybridStudioShell.vue";

installHybridFetchBridge();
createApp(HybridStudioShell).mount("#app");
