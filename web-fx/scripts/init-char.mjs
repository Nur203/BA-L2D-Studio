import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { parseSkelFile } from "./inspect-skel.mjs";

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);
const rootDir = path.resolve(__dirname, "..");
const publicDir = path.join(rootDir, "public");

const args = process.argv.slice(2);
const dryRun = args.includes("--dry-run");
const force = args.includes("--force");
const autoMode = args.includes("--auto");
const mixOnly = args.includes("--mix-only");
const targetArg = args.find((a) => !a.startsWith("-"));

const readJsonSafe = (filePath, fallback) => {
  if (!fs.existsSync(filePath)) return fallback;
  return JSON.parse(fs.readFileSync(filePath, "utf8"));
};

const loadMixinMap = (mixinDir) => {
  const map = new Map();
  if (!fs.existsSync(mixinDir)) return map;
  const walk = (dir) => {
    for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
      const full = path.join(dir, entry.name);
      if (entry.isDirectory()) {
        walk(full);
      } else if (entry.isFile() && /\.json$/i.test(entry.name)) {
        try {
          const obj = JSON.parse(fs.readFileSync(full, "utf8"));
          if (!obj || typeof obj.ClipName !== "string" || !obj.ClipName.trim()) continue;
          const name = obj.ClipName.trim();
          const key = name.toLowerCase();
          const introMix =
            obj.UseDefaultIntroMix === 0 && Number.isFinite(Number(obj.IntroMix))
              ? Number(obj.IntroMix)
              : null;
          const outroMix =
            obj.UseDefaultOutroMix === 0 && Number.isFinite(Number(obj.OutroMix))
              ? Number(obj.OutroMix)
              : null;
          const delayMs =
            obj.RandomTimingIntroDelayMode === 1 &&
            Number.isFinite(Number(obj.RandomDelayMin)) &&
            Number.isFinite(Number(obj.RandomDelayMax))
              ? [Math.round(Number(obj.RandomDelayMin) * 1000), Math.round(Number(obj.RandomDelayMax) * 1000)]
              : null;
          const track = Number.isInteger(Number(obj.Track)) ? Number(obj.Track) : null;
          const introDelay = Number.isFinite(Number(obj.IntroDelayDuration))
            ? Number(obj.IntroDelayDuration)
            : null;
          const repeatDelay =
            (Number(obj.RandomTimingIntroDelayMode) > 0 || Number(obj.PlayMode) === 3) &&
            Number.isFinite(Number(obj.RandomDelayMin)) &&
            Number.isFinite(Number(obj.RandomDelayMax)) &&
            Number(obj.RandomDelayMax) > 0
              ? [Number(obj.RandomDelayMin), Number(obj.RandomDelayMax)]
              : null;
          let extraLoop = null;
          if (Number.isFinite(Number(obj.AddRandomLoopMin)) && Number.isFinite(Number(obj.AddRandomLoopMax))) {
            const maxLoop = Math.min(1, Math.max(0, Math.round(Number(obj.AddRandomLoopMax))));
            const minLoop = Math.min(maxLoop, Math.max(0, Math.round(Number(obj.AddRandomLoopMin))));
            if (maxLoop > 0) extraLoop = [minLoop, maxLoop];
          }
          const playMode =
            obj.PlayMode != null && Number.isInteger(Number(obj.PlayMode))
              ? Number(obj.PlayMode)
              : null;
          const finishMode =
            obj.FinishMode != null && Number.isInteger(Number(obj.FinishMode))
              ? Number(obj.FinishMode)
              : null;
          const loop = obj.Loop != null ? obj.Loop === 1 : null;
          const isTrackMainIdle = obj.IsTrackMainIdle === 1;
          const blockInteraction = obj.BlockInteractionOnPlay === 1;
          map.set(key, {
            name,
            introMix,
            outroMix,
            delayMs,
            track,
            introDelay,
            repeatDelay,
            extraLoop,
            playMode,
            finishMode,
            loop,
            isTrackMainIdle,
            blockInteraction,
          });
        } catch (err) {
          console.warn(`[init-char] Ignoring malformed mixin JSON (${path.relative(rootDir, full)}): ${err.message}`);
        }
      }
    }
  };
  walk(mixinDir);
  return map;
};

const loadIntroCuts = (mixinDir) => {
  const primaryCuts = [];
  const numberedIntroCuts = [];
  const introCuts = [];
  const fxFallbackCuts = [];
  if (!fs.existsSync(mixinDir)) return primaryCuts;
  const walk = (dir) => {
    for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
      const full = path.join(dir, entry.name);
      if (entry.isDirectory()) {
        walk(full);
      } else if (entry.isFile() && /\.json$/i.test(entry.name)) {
        try {
          const obj = JSON.parse(fs.readFileSync(full, "utf8"));
          if (!Array.isArray(obj?.m_Clips)) continue;
          const isControlTrack =
            /^control track/i.test(entry.name) ||
            (typeof obj?.m_Name === "string" && /^control track/i.test(obj.m_Name.trim()));
          for (const clip of obj.m_Clips) {
            const name = clip?.m_DisplayName;
            if (typeof name !== "string") continue;
            const start = Number(clip.m_Start);
            const dur = Number(clip.m_Duration);
            if (!Number.isFinite(start) || !Number.isFinite(dur)) continue;
            const item = {
              name,
              start: Number(start.toFixed(3)),
              end: Number((start + dur).toFixed(3)),
            };
            const isAudioClip = /(?:^|[_\s-])(sfx|audio|bgm|se|voice)(?:$|[_\s-])/i.test(name);
            if (/^FX_All_Intro/i.test(name)) {
              primaryCuts.push(item);
            } else if (
              isControlTrack &&
              !isAudioClip &&
              /^FX_Intro[_-]?\d+(?:[_-]\d+)*$/i.test(name)
            ) {
              numberedIntroCuts.push(item);
            } else if (isControlTrack && !isAudioClip && /intro/i.test(name)) {
              introCuts.push(item);
            } else if (isControlTrack && !isAudioClip && /fx_/i.test(name)) {
              fxFallbackCuts.push(item);
            }
          }
        } catch {
          // already warned in loadMixinMap
        }
      }
    }
  };
  walk(mixinDir);
  const chosen =
    primaryCuts.length > 0
      ? primaryCuts
      : numberedIntroCuts.length > 0
        ? numberedIntroCuts
        : introCuts.length > 0
          ? introCuts
          : fxFallbackCuts;
  const seen = new Set();
  return chosen
    .filter((item) => {
      const key = `${item.name.toLowerCase()}|${item.start}|${item.end}`;
      if (seen.has(key)) return false;
      seen.add(key);
      return true;
    })
    .sort((a, b) => a.start - b.start || a.end - b.end);
};

const resolveMode = (mixinSize, cutsLen) => {
  const hasMixin = mixinSize > 0;
  const hasCuts = cutsLen > 0;
  if (hasMixin && hasCuts) return "mixin+controlTrack";
  if (hasMixin) return "mixin-only";
  if (hasCuts) return "controlTrack-only";
  return "fallback";
};

const applyMixinToRule = (ruleObj, mixinMap, { overwrite = true } = {}) => {
  if (!ruleObj || typeof ruleObj !== "object" || mixinMap.size === 0) return;
  const syncEntryList = (list, fallbackList = []) => {
    if (!Array.isArray(list)) return;
    const lastBySlot = new Map();
    for (const entry of fallbackList) {
      if (entry && typeof entry.name === "string" && entry.name !== "None") {
        lastBySlot.set(entry.slot ?? 0, entry.name);
      }
    }
    for (const entry of list) {
      if (!entry || typeof entry.name !== "string") continue;
      const slot = entry.slot ?? 0;
      if (entry.name !== "None") {
        lastBySlot.set(slot, entry.name);
        const clip = mixinMap.get(entry.name.toLowerCase());
        if (clip) {
          if (overwrite) {
            if (clip.introMix !== null) entry.mix = clip.introMix;
            else delete entry.mix;
          } else if (entry.mix === undefined && clip.introMix !== null) {
            entry.mix = clip.introMix;
          }
        }
      } else {
        const prevName = lastBySlot.get(slot);
        const clip = prevName ? mixinMap.get(prevName.toLowerCase()) : null;
        if (clip) {
          if (overwrite) {
            if (clip.outroMix !== null) entry.mix = clip.outroMix;
            else delete entry.mix;
          } else if (entry.mix === undefined && clip.outroMix !== null) {
            entry.mix = clip.outroMix;
          }
        }
      }
    }
  };

  syncEntryList(ruleObj.start);
  syncEntryList(ruleObj.additionalanim);
  syncEntryList(ruleObj.idle);
  if (ruleObj.idle_r && typeof ruleObj.idle_r === "object") {
    syncEntryList(ruleObj.idle_r.main);
    if (Array.isArray(ruleObj.idle_r.pool)) {
      for (const p of ruleObj.idle_r.pool) syncEntryList(p?.main);
    }
    const idleRName = ruleObj.idle_r.main?.[0]?.name;
    const idleRClip = typeof idleRName === "string" ? mixinMap.get(idleRName.toLowerCase()) : null;
    if (idleRClip) {
      if (overwrite) {
        if (idleRClip.delayMs) ruleObj.idle_r.delayMs = idleRClip.delayMs;
        if (idleRClip.outroMix !== null) ruleObj.idle_r.outroMix = idleRClip.outroMix;
        else delete ruleObj.idle_r.outroMix;
      } else {
        if (ruleObj.idle_r.delayMs === undefined && idleRClip.delayMs) {
          ruleObj.idle_r.delayMs = idleRClip.delayMs;
        }
        if (ruleObj.idle_r.outroMix === undefined && idleRClip.outroMix !== null) {
          ruleObj.idle_r.outroMix = idleRClip.outroMix;
        }
      }
    }
  }
  for (const val of Object.values(ruleObj)) {
    if (!val || typeof val !== "object" || Array.isArray(val)) continue;
    if (Array.isArray(val.main) || Array.isArray(val.after)) {
      syncEntryList(val.main);
      syncEntryList(val.after, val.main || []);
    }
  }
  const talkClips = [...mixinMap.values()]
    .filter(
      (c) =>
        /^Talk_\d+(_[AM])?$/i.test(c.name) &&
        (c.track > 0 || c.introMix !== null || c.outroMix !== null),
    )
    .sort((a, b) => a.name.localeCompare(b.name));
  if (talkClips.length > 0) {
    const prevTalkMix = !overwrite && ruleObj.talkMix && typeof ruleObj.talkMix === "object"
      ? ruleObj.talkMix
      : {};
    const talkMix = { ...prevTalkMix };
    for (const c of talkClips) {
      const next = {
        ...(c.track > 0 ? { slot: c.track } : {}),
        ...(c.introMix !== null ? { in: c.introMix } : {}),
        ...(c.outroMix !== null ? { out: c.outroMix } : {}),
      };
      talkMix[c.name] = !overwrite && prevTalkMix[c.name]
        ? { ...next, ...prevTalkMix[c.name] }
        : next;
    }
    ruleObj.talkMix = talkMix;
  } else if (overwrite) {
    delete ruleObj.talkMix;
  }
  const eyeCloseClips = [...mixinMap.values()]
    .filter((c) => /^Eye_Close/i.test(c.name))
    .sort((a, b) => a.name.localeCompare(b.name));
  if (eyeCloseClips.length > 0) {
    if (!Array.isArray(ruleObj.idle)) ruleObj.idle = [];
    for (const clip of eyeCloseClips) {
      const targetNameLower = clip.name.toLowerCase();
      let entry = ruleObj.idle.find(
        (e) => e && typeof e.name === "string" && e.name.toLowerCase() === targetNameLower,
      );
      const isNew = !entry;
      if (!entry) {
        entry = { name: clip.name, slot: clip.track > 0 ? clip.track : 4, loop: false };
        ruleObj.idle.push(entry);
      }
      if (overwrite || isNew) {
        entry.slot = clip.track > 0 ? clip.track : (entry.slot ?? 4);
        entry.loop = false;
        if (clip.introMix !== null) entry.mix = clip.introMix;
        else delete entry.mix;
        if (clip.outroMix !== null) entry.outroMix = clip.outroMix;
        else delete entry.outroMix;
        entry.delay = clip.introDelay ?? entry.delay ?? 3;
        if (clip.repeatDelay) entry.repeatDelay = clip.repeatDelay;
        if (clip.extraLoop) entry.extraLoop = clip.extraLoop;
        else delete entry.extraLoop;
        entry.deferOnInteraction = true;
      } else {
        if (!Number.isInteger(entry.slot)) entry.slot = clip.track > 0 ? clip.track : 4;
        if (typeof entry.loop !== "boolean") entry.loop = false;
        if (entry.mix === undefined && clip.introMix !== null) entry.mix = clip.introMix;
        if (entry.outroMix === undefined && clip.outroMix !== null) entry.outroMix = clip.outroMix;
        if (entry.delay === undefined) entry.delay = clip.introDelay ?? 3;
        if (entry.repeatDelay === undefined && clip.repeatDelay) entry.repeatDelay = clip.repeatDelay;
        if (entry.extraLoop === undefined && clip.extraLoop) entry.extraLoop = clip.extraLoop;
        if (entry.deferOnInteraction === undefined) entry.deferOnInteraction = true;
      }
    }
  }
};

const applyIntroFadeDefaults = (ruleObj, introCuts, { force = false } = {}) => {
  if (!ruleObj || !Array.isArray(introCuts) || introCuts.length === 0) return;
  const lastCut = introCuts[introCuts.length - 1];
  if (!Number.isFinite(lastCut?.end) || lastCut.end <= 0) return;
  const startEntry = ruleObj.start?.[0];
  const idleEntry = ruleObj.idle?.[0];
  if (!startEntry || !idleEntry) return;
  if (!force && (startEntry.effect || idleEntry.effect)) return;
  const fadeInDelay = Number(lastCut.end.toFixed(2));
  const fadeOutDelay = Number(Math.max(0, lastCut.end - 0.85).toFixed(2));
  startEntry.effect = { fadeOut: { delay: fadeOutDelay, duration: 0.7, color: "#FFFFFF" } };
  idleEntry.effect = { fadeIn: { delay: fadeInDelay, duration: 0.7, color: "#FFFFFF" } };
};

const DEFAULT_BOKEH_LAYERS = {
  large: {
    enabled: true,
    minDepth: 0.25,
    maxDepth: 0.55,
    beforeZoom: {
      enabled: true,
      count: 10,
      minRadius: 120,
      maxRadius: 180,
      minSpacingRatio: 0.75,
      shape: "gradient",
      opacity: 1,
      edgeSoftness: 1,
      randomness: 1.0,
      duration: 6.5,
      corners: [0, 1, 2, 3],
    },
    duringZoom: {
      enabled: true,
      count: 12,
      minRadius: 120,
      maxRadius: 180,
      minSpacingRatio: 0.55,
      shape: "gradient",
      opacity: 1,
      edgeSoftness: 1,
      randomness: 0.5,
      duration: 10.0,
      corners: [0, 1, 2, 3],
    },
    afterZoom: {
      enabled: true,
      count: 4,
      minRadius: 120,
      maxRadius: 180,
      minSpacingRatio: 0.45,
      shape: "gradient",
      opacity: 1,
      edgeSoftness: 1,
      randomness: 0.5,
      duration: 7.0,
      corners: [0, 1, 2, 3],
    },
  },
  small: {
    enabled: true,
    minDepth: 0.6,
    maxDepth: 0.95,
    beforeZoom: {
      enabled: true,
      count: 8,
      minRadius: 120,
      maxRadius: 180,
      minSpacingRatio: 0.85,
      shape: "gradient",
      opacity: 1,
      edgeSoftness: 1,
      randomness: 1.0,
      duration: 5.0,
      corners: [0, 1, 2, 3],
    },
    duringZoom: {
      enabled: true,
      count: 8,
      minRadius: 120,
      maxRadius: 180,
      minSpacingRatio: 0.65,
      shape: "gradient",
      opacity: 1,
      edgeSoftness: 1,
      randomness: 1.0,
      duration: 4.5,
      corners: [0, 1, 2, 3],
    },
    afterZoom: {
      enabled: true,
      count: 8,
      minRadius: 120,
      maxRadius: 180,
      minSpacingRatio: 0.55,
      shape: "gradient",
      opacity: 1,
      edgeSoftness: 1,
      randomness: 0.8,
      duration: 5.5,
      corners: [0, 1, 2, 3],
    },
  },
};

const ensureBokehLayerDefaults = (fxData) => {
  if (!fxData?.default || typeof fxData.default !== "object") return false;
  let changed = false;
  const root = fxData.default;
  if (!root.layers || typeof root.layers !== "object") {
    root.layers = {};
    changed = true;
  }
  const ringCenterDefault = root.ringCenter ?? 0.22;
  const ringFalloffDefault = root.ringFalloff ?? 1.0;

  for (const [layerKey, layerDef] of Object.entries(DEFAULT_BOKEH_LAYERS)) {
    if (!root.layers[layerKey] || typeof root.layers[layerKey] !== "object") {
      root.layers[layerKey] = {};
      changed = true;
    }
    const targetLayer = root.layers[layerKey];
    for (const [k, v] of Object.entries({
      enabled: layerDef.enabled,
      minDepth: layerDef.minDepth,
      maxDepth: layerDef.maxDepth,
      ringCenter: ringCenterDefault,
      ringFalloff: ringFalloffDefault,
    })) {
      if (targetLayer[k] === undefined) {
        targetLayer[k] = v;
        changed = true;
      }
    }
    for (const phaseKey of ["beforeZoom", "duringZoom", "afterZoom"]) {
      if (!targetLayer[phaseKey] || typeof targetLayer[phaseKey] !== "object") {
        targetLayer[phaseKey] = {};
        changed = true;
      }
      const targetPhase = targetLayer[phaseKey];
      const phaseDef = layerDef[phaseKey];
      for (const [pk, pv] of Object.entries(phaseDef)) {
        if (targetPhase[pk] === undefined) {
          targetPhase[pk] = Array.isArray(pv) ? [...pv] : pv;
          changed = true;
        }
      }
      if (targetPhase.ringCenter === undefined) {
        targetPhase.ringCenter = targetLayer.ringCenter;
        changed = true;
      }
      if (targetPhase.ringFalloff === undefined) {
        targetPhase.ringFalloff = targetLayer.ringFalloff;
        changed = true;
      }
    }
  }
  return changed;
};

const syncFxTimelinesFromIntroCuts = (introCuts, { dryRun = false, writeNow = true } = {}) => {
  const results = [];
  const hasCuts = Array.isArray(introCuts) && introCuts.length > 0;
  const lastCut = hasCuts ? introCuts[introCuts.length - 1] : null;
  for (const fxName of ["bokeh.json", "glitter.json"]) {
    const fxPath = path.join(publicDir, fxName);
    if (!fs.existsSync(fxPath)) continue;
    const fxData = readJsonSafe(fxPath, {});
    if (fxData?.default && typeof fxData.default === "object") {
      let dirty = false;
      if (lastCut) {
        fxData.default.timeline = { zoomStart: lastCut.start, zoomEnd: lastCut.end };
        dirty = true;
      }
      if (fxName === "bokeh.json" && ensureBokehLayerDefaults(fxData)) {
        dirty = true;
      }
      if (dirty) {
        if (writeNow && !dryRun) {
          fs.writeFileSync(fxPath, JSON.stringify(fxData, null, 2) + "\n", "utf8");
        }
        results.push([fxPath, fxData, `public/${fxName}`]);
      }
    }
  }
  return results;
};

const findFirstMatchingBone = (boneNames, patterns) => {
  for (const re of patterns) {
    const match = boneNames.find((name) => re.test(name));
    if (match) return match;
  }
  return null;
};

const resolveSkelPath = (arg) => {
  if (arg) {
    const candidates = [
      path.resolve(arg),
      path.join(publicDir, arg),
      path.join(publicDir, `${arg}.skel`),
      path.join(publicDir, `${arg}_home.skel`),
    ];
    return candidates.find((p) => fs.existsSync(p) && fs.statSync(p).isFile()) || null;
  }
  const files = fs
    .readdirSync(publicDir, { withFileTypes: true })
    .filter((d) => d.isFile() && /\.skel$/i.test(d.name))
    .map((d) => d.name)
    .sort();
  return files.length ? path.join(publicDir, files[0]) : null;
};

const skelPath = resolveSkelPath(targetArg);
if (!skelPath) {
  if (autoMode) {
    console.log("[init-char] --auto: No .skel file found in public/; skipping.");
    process.exit(0);
  }
  console.error("Error: No .skel file found in public/.");
  process.exit(1);
}

const skelBase = path.basename(skelPath, path.extname(skelPath));
const sidMatch = skelBase.match(/ch\d+/i);
const sid = sidMatch ? sidMatch[0].toUpperCase() : skelBase.replace(/_home$/i, "").toUpperCase();
const sidLower = sid.toLowerCase();
const mixinDir = path.join(publicDir, "mixin");
const mixinMap = loadMixinMap(mixinDir);
const introCuts = loadIntroCuts(mixinDir);

if (mixOnly) {
  const playRulePath = path.join(publicDir, "playRule.json");
  const playRuleData = readJsonSafe(playRulePath, {});
  const existingRule = playRuleData?.[sid];
  if (!existingRule || typeof existingRule !== "object") {
    console.error(`[init-char] --mix-only: playRule.json missing entry for "${sid}".`);
    process.exit(1);
  }
  applyMixinToRule(existingRule, mixinMap, { overwrite: true });
  applyIntroFadeDefaults(existingRule, introCuts, { force });
  console.log(
    `[init-char] --mix-only sid=${sid} mode=${resolveMode(mixinMap.size, introCuts.length)} mixin=${mixinMap.size} cuts=${introCuts.length}`,
  );
  if (dryRun) {
    console.log("[init-char] --dry-run enabled; no files written.");
  } else {
    fs.writeFileSync(playRulePath, JSON.stringify(playRuleData, null, 2) + "\n", "utf8");
    const written = ["public/playRule.json"];
    if (introCuts.length > 0) {
      const infoPath = path.join(publicDir, "info.json");
      const infoData = readJsonSafe(infoPath, {});
      if (infoData?.default && typeof infoData.default === "object") {
        infoData.default.introCuts = introCuts;
        fs.writeFileSync(infoPath, JSON.stringify(infoData, null, 2) + "\n", "utf8");
        written.push("public/info.json");
      }
      for (const [, , label] of syncFxTimelinesFromIntroCuts(introCuts, { dryRun, writeNow: true })) {
        written.push(label);
      }
    }
    console.log(`[init-char] Updated ${written.join(", ")}.`);
  }
  process.exit(0);
}

if (autoMode && !force) {
  const requiredFiles = ["info.json", "playRule.json", "subtitles.json"].map((f) =>
    path.join(publicDir, f),
  );
  if (requiredFiles.every((p) => fs.existsSync(p))) {
    console.log("[init-char] --auto: All JSONs already exist; skipping.");
    process.exit(0);
  }
}

const bgmDir = path.join(publicDir, "bgm");
const bgmFile = fs.existsSync(bgmDir)
  ? fs
      .readdirSync(bgmDir, { withFileTypes: true })
      .filter((d) => d.isFile() && /^Track_\d+\.ogg$/i.test(d.name))
      .map((d) => d.name)
      .sort()[0] || null
  : null;

const effectsRoot = path.join(publicDir, "effects");
let scannedEffects = [];
if (fs.existsSync(effectsRoot)) {
  const flatEffects = fs
    .readdirSync(effectsRoot, { withFileTypes: true })
    .filter((d) => d.isFile() && /\.json$/i.test(d.name))
    .map((d) => `./effects/${d.name}`)
    .sort();
  if (flatEffects.length > 0) {
    scannedEffects = flatEffects;
  } else {
    const dirEntry = fs
      .readdirSync(effectsRoot, { withFileTypes: true })
      .find((d) => d.isDirectory() && d.name.toLowerCase() === sidLower);
    if (dirEntry) {
      scannedEffects = fs
        .readdirSync(path.join(effectsRoot, dirEntry.name), { withFileTypes: true })
        .filter((d) => d.isFile() && /\.json$/i.test(d.name))
        .map((d) => `./effects/${dirEntry.name}/${d.name}`)
        .sort();
    }
  }
}

const voiceRoot = path.join(publicDir, "voice");
const voiceRegex = new RegExp(`^${sidLower}_memoriallobby_(\\d+)(?:_(\\d+))?\\.(?:ogg|wav|mp3)$`, "i");
const voiceMap = new Map();

const walkVoice = (dir, relParts = []) => {
  if (!fs.existsSync(dir)) return;
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, entry.name);
    if (entry.isDirectory()) {
      walkVoice(full, [...relParts, entry.name]);
    } else if (entry.isFile()) {
      const m = entry.name.match(voiceRegex);
      if (!m) continue;
      const key = entry.name.toLowerCase();
      const priority = relParts.length === 0 ? 2 : relParts.some((p) => p.toLowerCase() === "jp") ? 1 : 0;
      const prev = voiceMap.get(key);
      if (!prev || priority > prev.priority) {
        voiceMap.set(key, {
          file: entry.name,
          group: Number(m[1]),
          index: m[2] ? Number(m[2]) : 1,
          priority,
        });
      }
    }
  }
};
walkVoice(voiceRoot);

const voiceEntries = [...voiceMap.values()].sort(
  (a, b) => a.group - b.group || a.index - b.index || a.file.localeCompare(b.file),
);

const skelData = parseSkelFile(skelPath);
const boneNames = skelData.bones.map((b) => b.name);
const animNames = skelData.animations
  .map((a) => a.name)
  .filter((n) => !/(^|_|\/)dev($|_|\/)/i.test(n));
const CHEEK_END_RE = /(?:pinch.*end|^TouchEnd_\d+(?:_[AM])?$)/i;
const CHEEK_MAIN_RE = /(?:pinch|^Touch_\d+(?:_[AM])?$)/i;
const hasCheek = animNames.some((n) => CHEEK_MAIN_RE.test(n) || CHEEK_END_RE.test(n));

// --- 1. public/info.json ---
const infoPath = path.join(publicDir, "info.json");
const infoData = readJsonSafe(infoPath, {});
const prevInfo = infoData.default && typeof infoData.default === "object" ? infoData.default : {};

const scannedEffectSet = new Set(scannedEffects);
const existingOrderedEffects = Array.isArray(prevInfo.postProcessFiles)
  ? prevInfo.postProcessFiles.filter((f) => scannedEffectSet.has(f))
  : [];
const existingEffectSet = new Set(existingOrderedEffects);
const postProcessFiles = [
  ...existingOrderedEffects,
  ...scannedEffects.filter((f) => !existingEffectSet.has(f)),
];

const detectedCameraBone =
  findFirstMatchingBone(boneNames, [/^Main_Camera$/i, /camera/i]) || "";
const detectedPanBone =
  findFirstMatchingBone(boneNames, [/^BG$/i, /^01_All_Layer$/i, /^All_Layer$/i]) || "";
const cameraBone =
  !force && typeof prevInfo.cameraBone === "string"
    ? prevInfo.cameraBone
    : detectedCameraBone;
const panBone =
  !force && typeof prevInfo.panBone === "string"
    ? prevInfo.panBone
    : detectedPanBone;
const defaultMaskCameraTrack = {
  beforeZoom: { pan: true, zoom: true, absoluteZoom: false, zoomMultiplier: 1.0 },
  duringZoom: { pan: false, zoom: true, absoluteZoom: false, zoomMultiplier: 1.0 },
  afterZoom: { pan: false, zoom: false, absoluteZoom: false, zoomMultiplier: 1.0 },
};
const maskCameraTrack =
  !force && prevInfo.maskCameraTrack && typeof prevInfo.maskCameraTrack === "object"
    ? prevInfo.maskCameraTrack
    : defaultMaskCameraTrack;
const touchPointRot = boneNames.find((b) => /^touch_point_rot$/i.test(b)) || null;

const lookBone = findFirstMatchingBone(boneNames, [
  /^touch_eye$/i,
  /^touch_eye_key$/i,
  /eye.*target|look/i,
  /^head$/i,
]);

const pat1Hitbox = findFirstMatchingBone(boneNames, [
  /^touch_point(_?0?1)?$/i,
  /pat(_?0?1)?/i,
  /^head$/i,
]);

const hasPat2Anim = animNames.some(
  (n) => /^Pat2(_\d+)?(_[MA])?$/i.test(n) || /^HandFollow(?:End)?_\d+(_[MA])?$/i.test(n),
);
const pat2Hitbox = hasPat2Anim
  ? findFirstMatchingBone(boneNames, [
      /^touch_point_?0?2$/i,
      /pat.*2|touch.*2|hand/i,
      /^hair_rot$/i,
    ])
  : null;

const talkBone = findFirstMatchingBone(boneNames, [/^body_3_pos$/i, /^body/i]);
const cheekBone = hasCheek
  ? findFirstMatchingBone(boneNames, [/^touch_cheek$/i, /cheek|pinch/i])
  : null;

const withRotControl = (hitbox) => {
  if (!hitbox) return null;
  if (touchPointRot && touchPointRot !== hitbox) {
    return { hitbox, control: touchPointRot };
  }
  return hitbox;
};

const nextBones = {};
if (talkBone) nextBones.talk = talkBone;
if (lookBone) nextBones.look = lookBone;
if (pat1Hitbox) nextBones.pat1 = withRotControl(pat1Hitbox);
if (pat2Hitbox) nextBones.pat2 = withRotControl(pat2Hitbox);
if (cheekBone) nextBones.cheek = withRotControl(cheekBone);

const nextBounds = {};
for (const [boneKey, boundsKey] of [
  ["pat1", "pat1Bounds"],
  ["pat2", "pat2Bounds"],
  ["talk", "talkBounds"],
  ["cheek", "cheekBounds"],
]) {
  if (!nextBones[boneKey]) continue;
  nextBounds[boundsKey] =
    !force && Array.isArray(prevInfo[boundsKey])
      ? prevInfo[boundsKey]
      : [0.12, 0.1, 0, 0, 0];
}

const defaultLookClamp = { maxX: 160, maxY: 95, scaleX: 320, scaleY: 200 };
const defaultPat1Physics = { maxX: 160, maxY: 120, scaleX: 320, scaleY: 200 };
const hasHandFollowAnim = animNames.some((n) =>
  /^HandFollow(?:End)?_\d+(_[MA])?$/i.test(n),
);
const defaultPat2Physics = hasHandFollowAnim
  ? { mode: "follow", maxX: 650, maxY: 420, scaleX: 1400, scaleY: 900 }
  : { maxX: 120, maxY: 120, scaleX: 200, scaleY: 200 };
const hasPat2 = Boolean(hasPat2Anim || nextBones.pat2);

const isPlainObject = (v) => Boolean(v && typeof v === "object" && !Array.isArray(v));

const nextLookClamp =
  !force && isPlainObject(prevInfo.lookClamp)
    ? { ...defaultLookClamp, ...prevInfo.lookClamp }
    : defaultLookClamp;
const nextPat1Physics =
  !force && isPlainObject(prevInfo.pat1Physics)
    ? { ...defaultPat1Physics, ...prevInfo.pat1Physics }
    : defaultPat1Physics;
const nextPat2Physics = hasPat2
  ? !force && isPlainObject(prevInfo.pat2Physics)
    ? { ...defaultPat2Physics, ...prevInfo.pat2Physics }
    : defaultPat2Physics
  : null;

const nextDefaultInfo = {
  ...prevInfo,
  sid,
  resourceId: sid,
  ...(bgmFile ? { bgm: bgmFile } : {}),
  postProcessFiles,
  cameraBone,
  panBone,
  maskCameraTrack,
  scale: force || prevInfo.scale === undefined ? 1 : prevInfo.scale,
  ...(introCuts.length > 0
    ? { introCuts }
    : !force && Array.isArray(prevInfo.introCuts)
      ? { introCuts: prevInfo.introCuts }
      : {}),
  bones: nextBones,
  lookClamp: nextLookClamp,
  pat1Physics: nextPat1Physics,
  ...(nextPat2Physics ? { pat2Physics: nextPat2Physics } : {}),
  ...nextBounds,
};
if (!hasPat2) {
  delete nextDefaultInfo.pat2Physics;
}
delete nextDefaultInfo.physicsBones;
for (const k of Object.keys(nextDefaultInfo.bones)) {
  if (/^look\d+$/i.test(k)) delete nextDefaultInfo.bones[k];
}

const nextInfoData = {
  ...infoData,
  default: nextDefaultInfo,
};

// --- 2. public/playRule.json ---
const playRulePath = path.join(publicDir, "playRule.json");
const playRuleData = readJsonSafe(playRulePath, {});
const prevPlayRule =
  playRuleData[sid] && typeof playRuleData[sid] === "object" ? playRuleData[sid] : {};

const mappedAnims = new Set();
const findAnim = (re) => animNames.find((n) => re.test(n)) || null;
const filterAnims = (re) => animNames.filter((n) => re.test(n));

const slotForAnim = (name) => (/_M$/i.test(name) ? 1 : 2);
const resolveSlot = (name) => {
  const clip = mixinMap.get(name.toLowerCase());
  if (clip && Number.isInteger(clip.track) && (clip.track > 0 || /^(Start_)?Idle_01$/i.test(name))) {
    return clip.track;
  }
  return slotForAnim(name);
};
const toRuleEntries = (names, loop, existingList = []) =>
  names.map((name) => {
    mappedAnims.add(name);
    const prev = !force && Array.isArray(existingList)
      ? existingList.find((e) => e && e.name === name)
      : null;
    const entry = {
      name,
      slot: prev && Number.isInteger(prev.slot) ? prev.slot : resolveSlot(name),
      loop: prev && typeof prev.loop === "boolean" ? prev.loop : loop,
    };
    if (prev && prev.duration !== undefined) entry.duration = prev.duration;
    if (prev && prev.mix !== undefined) entry.mix = prev.mix;
    return entry;
  });

const buildMainEntries = (introNames, loopNames, existingList = []) => [
  ...toRuleEntries(introNames, false, existingList),
  ...toRuleEntries(loopNames, true, existingList),
];

const nextDefaultRule = {};

const startIdle = findAnim(/^Start_Idle_01$/i);
const idle01 = findAnim(/^Idle_01$/i);
const prevStartList = Array.isArray(prevPlayRule.start)
  ? prevPlayRule.start
  : prevPlayRule.home?.main;
const prevIdleList = Array.isArray(prevPlayRule.idle)
  ? prevPlayRule.idle
  : prevPlayRule.home?.main;

if (startIdle) {
  mappedAnims.add(startIdle);
  const prevStart = !force
    ? prevStartList?.find((e) => e && e.name === startIdle)
    : null;
  nextDefaultRule.start = [
    {
      name: startIdle,
      slot: 0,
      loop: false,
      ...(prevStart?.mix !== undefined ? { mix: prevStart.mix } : {}),
      ...(prevStart?.effect ? { effect: prevStart.effect } : {}),
    },
  ];
} else {
  nextDefaultRule.start = [];
}

const preservedAdditional =
  !force && Array.isArray(prevPlayRule.additionalanim)
    ? prevPlayRule.additionalanim
    : [];
for (const entry of preservedAdditional) {
  if (entry?.name) mappedAnims.add(entry.name);
}
nextDefaultRule.additionalanim = preservedAdditional;

const nextIdle = [];
if (idle01) {
  mappedAnims.add(idle01);
  const prevIdle = !force
    ? prevIdleList?.find((e) => e && e.name === idle01)
    : null;
  nextIdle.push({
    name: idle01,
    slot: 0,
    loop: true,
    ...(prevIdle?.mix !== undefined ? { mix: prevIdle.mix } : {}),
    ...(prevIdle?.effect ? { effect: prevIdle.effect } : {}),
  });
}
if (!force && Array.isArray(prevPlayRule.idle)) {
  for (const entry of prevPlayRule.idle) {
    if (!entry || entry.name === idle01) continue;
    if ((entry.slot ?? 0) > 0 || entry.repeatDelay != null || entry.delay != null) {
      if (entry.name) mappedAnims.add(entry.name);
      nextIdle.push(entry);
    }
  }
}
nextDefaultRule.idle = nextIdle;

const idleR = findAnim(/^idle_01_r$/i);
const prevIdleR = !force ? prevPlayRule.idle_r : null;
if (idleR || prevIdleR) {
  if (idleR) mappedAnims.add(idleR);
  const nextIdleR = {};
  const prevDelay = prevIdleR?.delayMs;
  const isZeroDelay =
    prevDelay === 0 ||
    (Array.isArray(prevDelay) &&
      prevDelay.length > 0 &&
      prevDelay.every((v) => typeof v === "number" && Number.isFinite(v) && v <= 0));
  if (prevDelay !== undefined && !isZeroDelay) {
    nextIdleR.delayMs = prevDelay;
  } else {
    nextIdleR.delayMs = [15000, 15000];
  }
  if (prevIdleR?.outroMix !== undefined) {
    nextIdleR.outroMix = prevIdleR.outroMix;
  }
  if (Array.isArray(prevIdleR?.pool) && prevIdleR.pool.length > 0) {
    nextIdleR.pool = prevIdleR.pool;
    for (const p of prevIdleR.pool) {
      for (const m of p?.main || []) {
        if (m?.name) mappedAnims.add(m.name);
      }
    }
  } else if (Array.isArray(prevIdleR?.main) && prevIdleR.main.length > 0) {
    nextIdleR.main = prevIdleR.main;
    for (const m of prevIdleR.main) {
      if (m?.name) mappedAnims.add(m.name);
    }
  } else if (idleR) {
    const idleRClip = mixinMap.get(idleR.toLowerCase());
    nextIdleR.main = [{ name: idleR, slot: idleRClip?.track > 0 ? idleRClip.track : 3, loop: false }];
  }
  if (Object.keys(nextIdleR).length > 0) {
    nextDefaultRule.idle_r = nextIdleR;
  }
}

const buildNoneEntries = (mainEntries, afterEntries, existingAfter = []) => {
  const slots = new Set(
    [...mainEntries, ...afterEntries]
      .map((e) => e?.slot)
      .filter((s) => typeof s === "number"),
  );
  if (slots.size === 0) slots.add(1);
  return [...slots]
    .sort((a, b) => a - b)
    .map((slot) => {
      const prevNone =
        !force && Array.isArray(existingAfter)
          ? existingAfter.find((e) => e && e.name === "None" && (e.slot ?? 0) === slot)
          : null;
      return prevNone && prevNone.mix !== undefined
        ? { name: "None", slot, mix: prevNone.mix }
        : { name: "None", slot };
    });
};

const pat01 = filterAnims(/^Pat_01(_[AM])?$/i);
const pat02 = filterAnims(/^Pat_02(_[AM])?$/i);
const patEnd01 = filterAnims(/^PatEnd_01(_[AM])?$/i);
if (pat01.length || pat02.length || patEnd01.length) {
  const main = buildMainEntries(pat01, pat02, prevPlayRule.pat?.main);
  const afterAnims = toRuleEntries(patEnd01, false, prevPlayRule.pat?.after);
  nextDefaultRule.pat = {
    main,
    after: [...afterAnims, ...buildNoneEntries(main, afterAnims, prevPlayRule.pat?.after)],
  };
}

let pat201 = filterAnims(/^Pat2_01(_[AM])?$/i);
let pat202 = filterAnims(/^Pat2_02(_[AM])?$/i);
let patEnd201 = filterAnims(/^Pat(?:End2|2End)_01(_[AM])?$/i);
if (!pat201.length && !pat202.length && !patEnd201.length) {
  pat201 = filterAnims(/^HandFollow_01(_[AM])?$/i);
  pat202 = filterAnims(/^HandFollow_02(_[AM])?$/i);
  patEnd201 = filterAnims(/^HandFollowEnd_01(_[AM])?$/i);
}
if (pat201.length || pat202.length || patEnd201.length) {
  const main = buildMainEntries(pat201, pat202, prevPlayRule.pat2?.main);
  const afterAnims = toRuleEntries(patEnd201, false, prevPlayRule.pat2?.after);
  nextDefaultRule.pat2 = {
    main,
    after: [...afterAnims, ...buildNoneEntries(main, afterAnims, prevPlayRule.pat2?.after)],
  };
} else if (!force && prevPlayRule.pat2) {
  nextDefaultRule.pat2 = prevPlayRule.pat2;
}

const look01 = filterAnims(/^Look_01(_[AM])?$/i);
const look02 = filterAnims(/^Look_02(_[AM])?$/i);
const lookEnd01 = filterAnims(/^LookEnd_01(_[AM])?$/i);
if (look01.length || look02.length || lookEnd01.length) {
  const main = buildMainEntries(look01, look02, prevPlayRule.look?.main);
  const afterAnims = toRuleEntries(lookEnd01, false, prevPlayRule.look?.after);
  nextDefaultRule.look = {
    main,
    after: [...afterAnims, ...buildNoneEntries(main, afterAnims, prevPlayRule.look?.after)],
  };
}

if (hasCheek) {
  const cheekEnd = filterAnims(CHEEK_END_RE);
  const cheekMainAll = filterAnims(CHEEK_MAIN_RE).filter((n) => !CHEEK_END_RE.test(n));
  const cheekLoop = cheekMainAll.filter((n) => /_0?2(_[AM])?$/i.test(n));
  const cheekIntro = cheekMainAll.filter((n) => !cheekLoop.includes(n));
  const mainEntries = cheekLoop.length
    ? buildMainEntries(cheekIntro, cheekLoop, prevPlayRule.cheek?.main)
    : toRuleEntries(cheekIntro, true, prevPlayRule.cheek?.main);
  const afterAnims = toRuleEntries(cheekEnd, false, prevPlayRule.cheek?.after);
  nextDefaultRule.cheek = {
    main: mainEntries,
    after: [...afterAnims, ...buildNoneEntries(mainEntries, afterAnims, prevPlayRule.cheek?.after)],
  };
} else if (!force && prevPlayRule.cheek) {
  nextDefaultRule.cheek = prevPlayRule.cheek;
}

if (!force) {
  for (const [key, val] of Object.entries(prevPlayRule)) {
    if (key in nextDefaultRule || key === "home") continue;
    nextDefaultRule[key] = val;
  }
  for (const val of Object.values(nextDefaultRule)) {
    if (!val || typeof val !== "object" || Array.isArray(val)) continue;
    for (const list of [val.main, val.after]) {
      if (!Array.isArray(list)) continue;
      for (const entry of list) {
        if (entry?.name && entry.name !== "None") mappedAnims.add(entry.name);
      }
    }
  }
}

for (const name of animNames) {
  if (/^Talk_\d+(_[AM])?$/i.test(name)) mappedAnims.add(name);
}

const usedSlots = new Set();
const collectSlots = (list) => {
  if (!Array.isArray(list)) return;
  for (const e of list) {
    if (Number.isInteger(e?.slot) && e.slot > 0) usedSlots.add(e.slot);
  }
};
collectSlots(nextDefaultRule.start);
collectSlots(nextDefaultRule.additionalanim);
collectSlots(nextDefaultRule.idle);
collectSlots(nextDefaultRule.idle_r?.main);
if (Array.isArray(nextDefaultRule.idle_r?.pool)) {
  for (const p of nextDefaultRule.idle_r.pool) collectSlots(p?.main);
}
for (const val of Object.values(nextDefaultRule)) {
  if (!val || typeof val !== "object" || Array.isArray(val)) continue;
  collectSlots(val.main);
  collectSlots(val.after);
}
const allocFreeSlot = () => {
  let s = 4;
  while (usedSlots.has(s)) s += 1;
  usedSlots.add(s);
  return s;
};

for (const name of animNames) {
  if (mappedAnims.has(name)) continue;
  const clip = mixinMap.get(name.toLowerCase());
  if (!clip) continue;
  if (clip.playMode === 2) {
    if (!nextDefaultRule.additionalanim.some((e) => e?.name?.toLowerCase() === name.toLowerCase())) {
      const slot = clip.track > 0 ? clip.track : allocFreeSlot();
      usedSlots.add(slot);
      nextDefaultRule.additionalanim.push({
        name,
        slot,
        loop: true,
        ...(clip.introMix !== null ? { mix: clip.introMix } : {}),
      });
    }
    mappedAnims.add(name);
  } else if (clip.playMode === 3) {
    const hasIdleR = Boolean(
      nextDefaultRule.idle_r?.main?.length || nextDefaultRule.idle_r?.pool?.length,
    );
    if ((clip.isTrackMainIdle || clip.blockInteraction) && !hasIdleR) {
      const slot = clip.track > 0 ? clip.track : 3;
      usedSlots.add(slot);
      nextDefaultRule.idle_r = {
        ...(clip.delayMs ? { delayMs: clip.delayMs } : {}),
        ...(clip.outroMix !== null ? { outroMix: clip.outroMix } : {}),
        main: [
          {
            name,
            slot,
            loop: false,
            ...(clip.introMix !== null ? { mix: clip.introMix } : {}),
          },
        ],
      };
    } else if (!nextDefaultRule.idle.some((e) => e?.name?.toLowerCase() === name.toLowerCase())) {
      const slot = clip.track > 0 ? clip.track : allocFreeSlot();
      usedSlots.add(slot);
      nextDefaultRule.idle.push({
        name,
        slot,
        loop: false,
        ...(clip.introMix !== null ? { mix: clip.introMix } : {}),
        ...(clip.outroMix !== null ? { outroMix: clip.outroMix } : {}),
        delay: clip.introDelay ?? 3,
        ...(clip.repeatDelay ? { repeatDelay: clip.repeatDelay } : {}),
        ...(clip.extraLoop ? { extraLoop: clip.extraLoop } : {}),
        ...(/^Eye_Close/i.test(name) ? { deferOnInteraction: true } : {}),
      });
    }
    mappedAnims.add(name);
  }
}

const isFreshRule = Object.keys(prevPlayRule).length === 0;
applyMixinToRule(nextDefaultRule, mixinMap, { overwrite: force || isFreshRule });
applyIntroFadeDefaults(nextDefaultRule, introCuts, { force });
if (Array.isArray(nextDefaultRule.idle)) {
  for (const entry of nextDefaultRule.idle) {
    if (entry?.name && /^Eye_Close/i.test(entry.name)) mappedAnims.add(entry.name);
  }
}

const unmappedAnims = animNames.filter((n) => !mappedAnims.has(n));
const defaultPlayRuleFallback = {
  start: nextDefaultRule.start || [],
  additionalanim: [],
  idle: idle01 ? [{ name: idle01, slot: 0, loop: true }] : [],
  ...(nextDefaultRule.idle_r ? { idle_r: nextDefaultRule.idle_r } : {}),
  ...(nextDefaultRule.pat ? { pat: nextDefaultRule.pat } : {}),
  ...(nextDefaultRule.look ? { look: nextDefaultRule.look } : {}),
};
const hasExistingDefaultRule =
  playRuleData.default && typeof playRuleData.default === "object";
const nextPlayRuleData = {
  ...playRuleData,
  default: hasExistingDefaultRule ? playRuleData.default : defaultPlayRuleFallback,
  [sid]: nextDefaultRule,
};

// --- 3. public/subtitles.json ---
const subtitlesPath = path.join(publicDir, "subtitles.json");
const subtitlesData = readJsonSafe(subtitlesPath, {});
const existingSubs = Array.isArray(subtitlesData.default) ? subtitlesData.default : [];
const existingSubByFile = new Map(
  existingSubs
    .filter((item) => item && typeof item.file === "string")
    .map((item) => [item.file.toLowerCase(), item.subtitle]),
);

const nextSubtitlesDefault = voiceEntries.map((v) => {
  const prevText = !force ? existingSubByFile.get(v.file.toLowerCase()) : "";
  const entry = {
    anim: `Talk_${String(v.group).padStart(2, "0")}`,
    file: v.file,
    subtitle: typeof prevText === "string" && prevText.length > 0 ? prevText : "",
  };
  if (v.index > 1) entry.append = true;
  return entry;
});

const nextSubtitlesData = {
  ...subtitlesData,
  default: nextSubtitlesDefault,
};

// --- Output & Write ---
console.log(
  `[init-char] sid=${sid} mode=${resolveMode(mixinMap.size, introCuts.length)} skel=${path.relative(rootDir, skelPath)} bgm=${bgmFile || "none"} effects=${postProcessFiles.length} voices=${voiceEntries.length} bones=${boneNames.length} anims=${animNames.length} mixin=${mixinMap.size} cuts=${introCuts.length}`,
);
for (const animName of unmappedAnims) {
  console.log(`[warn] Unmapped animation: ${animName}`);
}

const fxTimelineOutputs = syncFxTimelinesFromIntroCuts(introCuts, { dryRun, writeNow: false });

if (dryRun) {
  console.log("[init-char] --dry-run enabled; no files written.");
  console.log("info.json.default.cameraBone:", JSON.stringify(nextDefaultInfo.cameraBone));
  console.log("info.json.default.panBone:", JSON.stringify(nextDefaultInfo.panBone));
  console.log("info.json.default.maskCameraTrack:", JSON.stringify(nextDefaultInfo.maskCameraTrack));
  console.log("info.json.default.bones:", JSON.stringify(nextDefaultInfo.bones));
  console.log("info.json.default.bounds:", JSON.stringify(nextBounds));
  if (fxTimelineOutputs.length) {
    console.log("fx timeline auto-fill:", fxTimelineOutputs.map(([, , label]) => label).join(", "));
  }
  console.log(`playRule.json.${sid} keys:`, Object.keys(nextDefaultRule).join(", "));
  const fmtRule = (list = []) => list.map((e) => `${e.name}:${e.slot}`).join(", ");
  console.log(`playRule.json.${sid}.additionalanim: [${fmtRule(nextDefaultRule.additionalanim)}]`);
  console.log(`playRule.json.${sid}.idle: [${fmtRule(nextDefaultRule.idle)}]`);
  for (const key of ["pat", "pat2", "look", "cheek"]) {
    const rule = nextDefaultRule[key];
    if (!rule) continue;
    console.log(`playRule.json.${sid}.${key}: main=[${fmtRule(rule.main)}] after=[${fmtRule(rule.after)}]`);
  }
  console.log("playRule.json.default preserved:", hasExistingDefaultRule);
  console.log("subtitles.json.default count:", nextSubtitlesDefault.length);
  console.log(
    "subtitles.json.default entries:",
    nextSubtitlesDefault
      .map((e) => `${e.anim}:${e.file}${e.append ? "(append)" : ""}`)
      .join(", "),
  );
} else {
  const outputs = [
    [infoPath, nextInfoData, "public/info.json"],
    [playRulePath, nextPlayRuleData, "public/playRule.json"],
    [subtitlesPath, nextSubtitlesData, "public/subtitles.json"],
  ];
  const written = [];
  for (const [filePath, data, label] of outputs) {
    if (autoMode && !force && fs.existsSync(filePath)) continue;
    fs.writeFileSync(filePath, JSON.stringify(data, null, 2) + "\n", "utf8");
    written.push(label);
  }
  if (!autoMode || force) {
    for (const [filePath, data, label] of fxTimelineOutputs) {
      fs.writeFileSync(filePath, JSON.stringify(data, null, 2) + "\n", "utf8");
      written.push(label);
    }
  }
  console.log(`[init-char] ${written.length ? `Updated ${written.join(", ")}.` : "No files written."}`);
}
