import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const rootDir = path.resolve(__dirname, "..");
const distDir = path.join(rootDir, "dist");
const templatePath = path.join(rootDir, "project.template.json");
const defaultsPath = path.join(rootDir, "wallpaper.defaults.json");

const printHelp = () => {
  console.log(`Usage: node scripts/sync-engine.mjs [options]

Options:
  --target <dir>   Root directory containing Wallpaper Engine project subfolders
                   (falls back to WE_PROJECTS_DIR in env or .env.local)
  --only <csv>     Comma-separated subfolder names to sync
  --merge-props       Add missing general.properties keys from project.template.json
                      without altering existing values or metadata
  --sync-props-layout Sync general.properties layout metadata (order/index/text/condition/type/min/max/step)
                      from project.template.json while preserving existing values; removes pp_header
  --sync-description  Sync description from project.template.json (auto-replaces [NAME] from target title)
  --dry-run           Print planned changes without writing files
  --help, -h          Show this help message`);
};

const readEnvLocal = () => {
  const envPath = path.join(rootDir, ".env.local");
  if (!fs.existsSync(envPath)) return "";
  for (const line of fs.readFileSync(envPath, "utf8").split(/\r?\n/)) {
    const trimmed = line.trim();
    if (!trimmed || trimmed.startsWith("#")) continue;
    const eqIdx = trimmed.indexOf("=");
    if (eqIdx <= 0) continue;
    const k = trimmed.slice(0, eqIdx).trim();
    if (k === "WE_PROJECTS_DIR") {
      return trimmed.slice(eqIdx + 1).trim().replace(/^["']|["']$/g, "");
    }
  }
  return "";
};

const args = process.argv.slice(2);
if (args.includes("--help") || args.includes("-h")) {
  printHelp();
  process.exit(0);
}

let targetArg = "";
let onlyArg = "";
let dryRun = false;
let mergeProps = false;
let syncPropsLayout = false;
let syncDescription = false;

for (let i = 0; i < args.length; i++) {
  const arg = args[i];
  if (arg === "--dry-run") {
    dryRun = true;
  } else if (arg === "--merge-props") {
    mergeProps = true;
  } else if (arg === "--sync-props-layout") {
    syncPropsLayout = true;
  } else if (arg === "--sync-description") {
    syncDescription = true;
  } else if (arg === "--target" && args[i + 1]) {
    targetArg = args[++i];
  } else if (arg.startsWith("--target=")) {
    targetArg = arg.slice("--target=".length);
  } else if (arg === "--only" && args[i + 1]) {
    onlyArg = args[++i];
  } else if (arg.startsWith("--only=")) {
    onlyArg = arg.slice("--only=".length);
  }
}

const targetRoot = path.resolve(targetArg || process.env.WE_PROJECTS_DIR || readEnvLocal() || "");
if (!targetArg && !process.env.WE_PROJECTS_DIR && !readEnvLocal()) {
  console.error("[sync-engine] Missing --target <dir> or WE_PROJECTS_DIR env/.env.local");
  process.exit(1);
}
if (!fs.existsSync(targetRoot) || !fs.statSync(targetRoot).isDirectory()) {
  console.error(`[sync-engine] Target directory not found: ${targetRoot}`);
  process.exit(1);
}

const distIndex = path.join(distDir, "index.html");
const distAssets = path.join(distDir, "assets");
if (!fs.existsSync(distIndex) || !fs.existsSync(distAssets)) {
  console.error("[sync-engine] Missing dist/index.html or dist/assets/. Run npm run build first.");
  process.exit(1);
}

const onlySet = onlyArg
  ? new Set(onlyArg.split(",").map((s) => s.trim()).filter(Boolean))
  : null;

const isWeTarget = (dir) =>
  ["project.json", "info.json", "playRule.json"].every((f) => fs.existsSync(path.join(dir, f)));

const targets = fs
  .readdirSync(targetRoot, { withFileTypes: true })
  .filter((d) => d.isDirectory() && (!onlySet || onlySet.has(d.name)))
  .map((d) => ({ name: d.name, dir: path.join(targetRoot, d.name) }))
  .filter((t) => isWeTarget(t.dir));

if (targets.length === 0) {
  console.warn(`[sync-engine] No matching Wallpaper Engine project folders in ${targetRoot}`);
  process.exit(0);
}

const templateJson =
  (mergeProps || syncPropsLayout || syncDescription) && fs.existsSync(templatePath)
    ? JSON.parse(fs.readFileSync(templatePath, "utf8"))
    : null;
const templateProps =
  (mergeProps || syncPropsLayout) && templateJson
    ? templateJson?.general?.properties || {}
    : null;
if (templateProps && fs.existsSync(defaultsPath)) {
  const defaults = JSON.parse(fs.readFileSync(defaultsPath, "utf8"));
  for (const [k, v] of Object.entries(defaults)) {
    if (templateProps[k] && typeof templateProps[k] === "object") {
      templateProps[k].value = v;
    }
  }
}
const templateDescription =
  syncDescription && typeof templateJson?.description === "string"
    ? templateJson.description
    : null;
const LAYOUT_FIELDS = ["order", "index", "text", "condition", "type", "min", "max", "step"];

const extractCharName = (projJson, fallbackName) => {
  const title = typeof projJson?.title === "string" ? projJson.title.trim() : "";
  const m1 = title.match(/Interactive\s+(.+?)\s+Memorial\s+Lobby/i);
  if (m1?.[1]) return m1[1].trim();
  const m2 = title.match(/^(.+?)\s+Memorial\s+Lobby/i);
  if (m2?.[1]) return m2[1].trim();
  return title || fallbackName;
};

const optionalEngineFiles = ["css/base.css", "js/spine-webgl-4.2.js"].filter((rel) =>
  fs.existsSync(path.join(distDir, rel)),
);

for (const { name, dir } of targets) {
  const targetAssets = path.join(dir, "assets");
  const targetIndex = path.join(dir, "index.html");
  let addedProps = [];
  let updatedProps = [];
  let removedProps = [];
  let descriptionUpdated = false;

  if (((mergeProps || syncPropsLayout) && templateProps) || (syncDescription && templateDescription !== null)) {
    const projFile = path.join(dir, "project.json");
    const projJson = JSON.parse(fs.readFileSync(projFile, "utf8"));
    let projDirty = false;

    if ((mergeProps || syncPropsLayout) && templateProps) {
      const targetProps = projJson?.general?.properties;
      if (targetProps && typeof targetProps === "object") {
        for (const [key, def] of Object.entries(templateProps)) {
          if (!(key in targetProps)) {
            addedProps.push(key);
            if (!dryRun) targetProps[key] = structuredClone(def);
          } else if (syncPropsLayout) {
            const cur = targetProps[key];
            let changed = false;
            for (const field of LAYOUT_FIELDS) {
              if (field in def) {
                if (cur[field] !== def[field]) {
                  changed = true;
                  if (!dryRun) cur[field] = def[field];
                }
              } else if (field === "condition" && "condition" in cur) {
                changed = true;
                if (!dryRun) delete cur.condition;
              }
            }
            if (changed) updatedProps.push(key);
          }
        }
        if (syncPropsLayout && "pp_header" in targetProps) {
          removedProps.push("pp_header");
          if (!dryRun) delete targetProps.pp_header;
        }
        if (addedProps.length > 0 || updatedProps.length > 0 || removedProps.length > 0) {
          projDirty = true;
        }
      }
    }

    if (syncDescription && templateDescription !== null) {
      const charName = extractCharName(projJson, name);
      const nextDesc = templateDescription.replaceAll("[NAME]", charName);
      if (projJson.description !== nextDesc) {
        descriptionUpdated = true;
        projDirty = true;
        if (!dryRun) projJson.description = nextDesc;
      }
    }

    if (!dryRun && projDirty) {
      fs.writeFileSync(projFile, `${JSON.stringify(projJson, null, 2)}\n`, "utf8");
    }
  }

  if (!dryRun) {
    const stamp = `${process.pid}.${Date.now()}`;
    const tmpAssets = path.join(dir, `.assets.tmp.${stamp}`);
    const bakAssets = path.join(dir, `.assets.bak.${stamp}`);
    const hadTargetAssets = fs.existsSync(targetAssets);
    try {
      fs.cpSync(distAssets, tmpAssets, { recursive: true });
      if (hadTargetAssets) {
        fs.renameSync(targetAssets, bakAssets);
      }
      fs.renameSync(tmpAssets, targetAssets);
      if (hadTargetAssets) {
        fs.rmSync(bakAssets, { recursive: true, force: true });
      }
    } catch (err) {
      fs.rmSync(tmpAssets, { recursive: true, force: true });
      if (hadTargetAssets && !fs.existsSync(targetAssets) && fs.existsSync(bakAssets)) {
        fs.renameSync(bakAssets, targetAssets);
      }
      throw err;
    }
    fs.copyFileSync(distIndex, targetIndex);
    for (const rel of optionalEngineFiles) {
      const dst = path.join(dir, rel);
      fs.mkdirSync(path.dirname(dst), { recursive: true });
      fs.copyFileSync(path.join(distDir, rel), dst);
    }
  }

  const propNotes = [];
  if (mergeProps || syncPropsLayout) propNotes.push(`+${addedProps.length} added`);
  if (syncPropsLayout) {
    propNotes.push(`~${updatedProps.length} updated`);
    if (removedProps.length > 0) propNotes.push(`-${removedProps.length} removed`);
  }
  const propNote = propNotes.length ? `, props(${propNotes.join(", ")})` : "";
  const descNote = syncDescription ? `, desc(${descriptionUpdated ? "updated" : "unchanged"})` : "";
  console.log(
    `[sync-engine] ${dryRun ? "[dry-run] " : ""}${name}: index.html + assets/ + ${optionalEngineFiles.length} runtime file(s)${propNote}${descNote}`,
  );
}
