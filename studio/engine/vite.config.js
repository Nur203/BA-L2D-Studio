import fs from "node:fs";
import path from "node:path";
import { fileURLToPath, URL } from "node:url";

import { defineConfig } from "vite";
import vue from "@vitejs/plugin-vue";

const DEV_SAVE_JSON_ALLOWLIST = new Set([
  "info.json",
  "subtitles.json",
  "playRule.json",
  "bokeh.json",
  "glitter.json",
  "effects/ChromaticAberration.json",
  "effects/ColorAdjustments.json",
  "effects/DepthOfField.json",
  "effects/LiftGammaGain.json",
  "effects/PaniniProjection.json",
]);
const DEV_SAVE_PNG_RE = /^masks\/[a-zA-Z0-9_-]+\.png$/;
const MAX_DEV_BODY_BYTES = 5 * 1024 * 1024;

function devSavePlugin() {
  const publicDir = fileURLToPath(new URL("./public", import.meta.url));
  const sendJson = (res, status, data) => {
    res.statusCode = status;
    res.setHeader("Content-Type", "application/json");
    res.end(JSON.stringify(data));
  };

  return {
    name: "dev-save-middleware",
    configureServer(server) {
      server.middlewares.use("/__dev/save", (req, res) => {
        if (req.method !== "POST") {
          return sendJson(res, 405, { ok: false, error: "POST required" });
        }

        const contentType = String(req.headers["content-type"] || "").toLowerCase();
        if (!contentType.startsWith("application/json")) {
          return sendJson(res, 415, { ok: false, error: "Content-Type must be application/json" });
        }

        const fetchSite = String(req.headers["sec-fetch-site"] || "").toLowerCase();
        if (fetchSite && fetchSite !== "same-origin" && fetchSite !== "none") {
          return sendJson(res, 403, { ok: false, error: "Cross-site request blocked" });
        }

        const origin = req.headers.origin;
        const host = req.headers.host;
        if (origin) {
          try {
            if (!host || new URL(origin).host !== host) {
              return sendJson(res, 403, { ok: false, error: "Cross-origin request blocked" });
            }
          } catch (_) {
            return sendJson(res, 403, { ok: false, error: "Invalid Origin header" });
          }
        }

        let size = 0;
        let aborted = false;
        const chunks = [];
        req.on("data", (chunk) => {
          size += chunk.length;
          if (size > MAX_DEV_BODY_BYTES) {
            aborted = true;
            sendJson(res, 400, { ok: false, error: "Payload too large" });
            req.destroy();
            return;
          }
          chunks.push(chunk);
        });
        req.on("error", (err) => {
          if (!aborted) sendJson(res, 400, { ok: false, error: err.message });
        });
        req.on("end", () => {
          if (aborted) return;
          try {
            const body = JSON.parse(Buffer.concat(chunks).toString("utf8"));
            const relPath = typeof body?.path === "string" ? body.path.trim() : "";
            const isJson = DEV_SAVE_JSON_ALLOWLIST.has(relPath);
            const isPng = DEV_SAVE_PNG_RE.test(relPath);
            if (
              !relPath ||
              relPath.startsWith("/") ||
              relPath.includes("\\") ||
              relPath.includes("..") ||
              (!isJson && !isPng)
            ) {
              return sendJson(res, 400, { ok: false, error: `Disallowed path: ${relPath}` });
            }

            const targetPath = path.resolve(publicDir, relPath);
            const publicPrefix = publicDir.endsWith(path.sep) ? publicDir : `${publicDir}${path.sep}`;
            if (!targetPath.startsWith(publicPrefix)) {
              return sendJson(res, 400, { ok: false, error: "Path escapes public/" });
            }

            let outBuf;
            if (isJson) {
              if (body.content === undefined) {
                return sendJson(res, 400, { ok: false, error: "Missing JSON content" });
              }
              const parsed =
                typeof body.content === "string" ? JSON.parse(body.content) : body.content;
              if (!parsed || typeof parsed !== "object") {
                return sendJson(res, 400, { ok: false, error: "Invalid JSON object" });
              }
              outBuf = Buffer.from(`${JSON.stringify(parsed, null, 2)}\n`, "utf8");
            } else {
              const rawUrl = typeof body.dataUrl === "string" ? body.dataUrl : "";
              if (!rawUrl.startsWith("data:image/png;base64,")) {
                return sendJson(res, 400, { ok: false, error: "Invalid PNG dataUrl" });
              }
              outBuf = Buffer.from(rawUrl.slice("data:image/png;base64,".length), "base64");
              if (outBuf.length < 8 || outBuf[0] !== 0x89 || outBuf[1] !== 0x50) {
                return sendJson(res, 400, { ok: false, error: "Corrupt PNG data" });
              }
            }

            fs.mkdirSync(path.dirname(targetPath), { recursive: true });
            const tmpPath = `${targetPath}.${process.pid}.${Date.now()}.tmp`;
            fs.writeFileSync(tmpPath, outBuf);
            fs.renameSync(tmpPath, targetPath);
            return sendJson(res, 200, { ok: true, path: relPath });
          } catch (err) {
            return sendJson(res, 400, { ok: false, error: err?.message || "Invalid request" });
          }
        });
      });

      const watchFiles = [...DEV_SAVE_JSON_ALLOWLIST].map((f) => path.resolve(publicDir, f));
      const watchSet = new Set(watchFiles.map((f) => f.toLowerCase()));
      const debounceTimers = new Map();
      server.watcher.add(watchFiles);
      const notifyJsonChange = (changedPath) => {
        if (!changedPath || changedPath.endsWith(".tmp")) return;
        const resolved = path.resolve(changedPath);
        if (!watchSet.has(resolved.toLowerCase())) return;
        const file = path.basename(resolved);
        clearTimeout(debounceTimers.get(file));
        debounceTimers.set(
          file,
          setTimeout(() => {
            debounceTimers.delete(file);
            server.ws.send({
              type: "custom",
              event: "dev:json-updated",
              data: { file },
            });
          }, 120),
        );
      };
      server.watcher.on("change", notifyJsonChange);
      server.watcher.on("add", notifyJsonChange);
    },
  };
}

function excludeMixinFromDistPlugin() {
  let outDir = "dist";
  return {
    name: "exclude-mixin-from-dist",
    apply: "build",
    configResolved(cfg) {
      outDir = cfg.build.outDir || "dist";
    },
    closeBundle() {
      fs.rmSync(path.resolve(outDir, "mixin"), { recursive: true, force: true });
    },
  };
}

function copyStudioEngineAssetsPlugin() {
  return {
    name: "copy-studio-engine-assets",
    apply: "build",
    closeBundle() {
      for (const dir of ["css", "js"]) {
        const src = path.resolve("public", dir);
        const dst = path.resolve("dist-studio", dir);
        if (fs.existsSync(src)) fs.cpSync(src, dst, { recursive: true });
      }
    },
  };
}

// https://vite.dev/config/
export default defineConfig(({ mode }) => {
  const isStudio = mode === "studio";
  const isHybrid = mode === "hybrid";
  if (isHybrid) {
    return {
      base: "/__ui/devtools/",
      publicDir: false,
      define: { "import.meta.env.DEV": "true" },
      build: {
        outDir: "dist-hybrid",
        emptyOutDir: true,
        chunkSizeWarningLimit: 1000,
        rollupOptions: {
          input: fileURLToPath(new URL("./hybrid.html", import.meta.url)),
        },
      },
      plugins: [vue()],
      resolve: {
        alias: {
          "@": fileURLToPath(new URL("./src", import.meta.url)),
          "@js": fileURLToPath(new URL("./src/js", import.meta.url)),
        },
      },
    };
  }
  return {
    base: "./",
    ...(isStudio
      ? {
          publicDir: false,
          define: { "import.meta.env.DEV": "true" },
        }
      : {}),
    build: {
      ...(isStudio ? { outDir: "dist-studio" } : {}),
      chunkSizeWarningLimit: 1000,
    },
    plugins: [
      vue(),
      devSavePlugin(),
      excludeMixinFromDistPlugin(),
      ...(isStudio ? [copyStudioEngineAssetsPlugin()] : []),
    ],
    resolve: {
      alias: {
        "@": fileURLToPath(new URL("./src", import.meta.url)),
        "@js": fileURLToPath(new URL("./src/js", import.meta.url)),
      },
    },
  };
});
