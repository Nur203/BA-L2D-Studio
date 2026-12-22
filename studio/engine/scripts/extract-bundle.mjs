import fs from "node:fs";
import path from "node:path";
import os from "node:os";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const rootDir = path.resolve(__dirname, "..");
const publicDir = path.join(rootDir, "public");

const EFFECTS = new Map(
  ["ChromaticAberration", "ColorAdjustments", "DepthOfField", "LiftGammaGain", "PaniniProjection"].map((n) => [
    n.toLowerCase(),
    n,
  ])
);

const printHelp = () => {
  console.log(`Usage: npm run extract:bundle -- [options] [inputPath...]

Extract Blue Archive .bundle files/folders via AssetStudio.CLI.exe (and optionally
download Memorial Lobby bundles + JP voices automatically via baad.exe & baax.exe),
then copy only Spine, URP effect, mixin/intro, and audio assets into public/.

Examples:
  npm run extract:bundle -- --download CH0321 --bgm 351 --clean --init
  npm run extract:bundle -- ./bundles/CH0317 --init --clean
  npm run extract:bundle -- ./a.bundle ./b.bundle --dry-run

Options:
  --download <id>    Download Memorial Lobby bundles & JP voices for character ID (alias: --char)
  --bgm <track>      Download BGM track via BAAD (e.g. 351, "Track 351", Theme_351) (alias: --track)
  --baad-dir <dir>   Directory containing baad.exe & baax.exe (or set BAAD_DIR)
  --server <name>    BAAD server: japan | global | china (default: japan)
  --platform <name>  BAAD platform: windows | android | ios (default: windows)
  --cli <path>       Path to AssetStudio.CLI.exe (or set ASSETSTUDIO_CLI)
  --game <name>      Game preset for AssetStudio.CLI.exe (default: Normal)
  --init             Run scripts/init-char.mjs after copying assets
  --clean            Clean public/ before extraction (keep masks/, js/, css/, glitter.json, bokeh.json)
  --dry-run          Extract to temp and list planned copies without writing to public/
  --force            Forward --force to init-char.mjs when --init is set
  --keep-temp        Keep temp extraction directory and print its path
  -h, --help         Show this help and exit`);
};

const parseArgs = (argv) => {
  const opts = {
    download: null,
    bgm: null,
    baadDir: null,
    server: "japan",
    platform: "windows",
    cli: null,
    game: "Normal",
    init: false,
    clean: false,
    dryRun: false,
    force: false,
    keepTemp: false,
    help: false,
  };
  const inputs = [];
  const takeValue = (flag, i) => {
    if (i + 1 >= argv.length) throw new Error(`${flag} requires a value`);
    return argv[i + 1];
  };
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (a === "-h" || a === "--help") opts.help = true;
    else if (a === "--init") opts.init = true;
    else if (a === "--clean") opts.clean = true;
    else if (a === "--dry-run") opts.dryRun = true;
    else if (a === "--force") opts.force = true;
    else if (a === "--keep-temp") opts.keepTemp = true;
    else if (a === "--download" || a === "--char") {
      opts.download = takeValue(a, i++);
    } else if (a.startsWith("--download=")) {
      opts.download = a.slice("--download=".length);
      if (!opts.download) throw new Error("--download requires a character ID");
    } else if (a.startsWith("--char=")) {
      opts.download = a.slice("--char=".length);
      if (!opts.download) throw new Error("--char requires a character ID");
    } else if (a === "--bgm" || a === "--track") {
      opts.bgm = takeValue(a, i++);
    } else if (a.startsWith("--bgm=")) {
      opts.bgm = a.slice("--bgm=".length);
      if (!opts.bgm) throw new Error("--bgm requires a track number/name");
    } else if (a.startsWith("--track=")) {
      opts.bgm = a.slice("--track=".length);
      if (!opts.bgm) throw new Error("--track requires a track number/name");
    } else if (a === "--baad-dir") {
      opts.baadDir = takeValue(a, i++);
    } else if (a.startsWith("--baad-dir=")) {
      opts.baadDir = a.slice("--baad-dir=".length);
      if (!opts.baadDir) throw new Error("--baad-dir requires a path");
    } else if (a === "--server") {
      opts.server = takeValue(a, i++);
    } else if (a.startsWith("--server=")) {
      opts.server = a.slice("--server=".length);
      if (!opts.server) throw new Error("--server requires a value");
    } else if (a === "--platform") {
      opts.platform = takeValue(a, i++);
    } else if (a.startsWith("--platform=")) {
      opts.platform = a.slice("--platform=".length);
      if (!opts.platform) throw new Error("--platform requires a value");
    } else if (a === "--cli") {
      opts.cli = takeValue(a, i++);
    } else if (a.startsWith("--cli=")) {
      opts.cli = a.slice(6);
      if (!opts.cli) throw new Error("--cli requires a path");
    } else if (a === "--game") {
      opts.game = takeValue(a, i++);
    } else if (a.startsWith("--game=")) {
      opts.game = a.slice(7);
      if (!opts.game) throw new Error("--game requires a name");
    } else if (a.startsWith("-")) {
      throw new Error(`Unknown option: ${a}`);
    } else {
      inputs.push(a);
    }
  }
  return { opts, inputs };
};

const resolveExecutable = (exeName, explicitDir = null) => {
  const pathDirs = process.env.PATH ? process.env.PATH.split(path.delimiter) : [];
  const candidates = [
    explicitDir ? path.join(explicitDir, exeName) : null,
    process.env.BAAD_DIR ? path.join(process.env.BAAD_DIR, exeName) : null,
    path.join(rootDir, "tools", "BAAD", exeName),
    path.join(rootDir, "tools", exeName),
    path.join(os.homedir(), "Downloads", "BAAD", exeName),
    ...pathDirs.map((d) => path.join(d, exeName)),
  ].filter(Boolean);
  return candidates.map((c) => path.resolve(c)).find((c) => fs.existsSync(c)) || null;
};

const resolveCliPath = (explicitCli) => {
  if (explicitCli) {
    const p = path.resolve(explicitCli);
    return fs.existsSync(p) ? p : null;
  }
  const candidates = [
    process.env.ASSETSTUDIO_CLI,
    path.join(rootDir, "tools", "AssetStudioCLI", "AssetStudio.CLI.exe"),
    path.join(rootDir, "tools", "AssetStudio.CLI.exe"),
    ...(process.env.PATH ? process.env.PATH.split(path.delimiter).map((d) => path.join(d, "AssetStudio.CLI.exe")) : []),
  ].filter(Boolean);
  return candidates.map((c) => path.resolve(c)).find((c) => fs.existsSync(c)) || null;
};

const walkFiles = (dir, out = []) => {
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, entry.name);
    if (entry.isDirectory()) walkFiles(full, out);
    else if (entry.isFile()) out.push(full);
  }
  return out;
};

const parseJsonSafe = (filePath) => {
  try {
    return JSON.parse(fs.readFileSync(filePath, "utf8"));
  } catch {
    return null;
  }
};

const CLEAN_KEEP = new Set(["masks", "mask", "js", "css", "glitter.json", "bokeh.json"]);

const cleanPublicDir = () => {
  if (!fs.existsSync(publicDir)) return [];
  const removed = [];
  for (const entry of fs.readdirSync(publicDir, { withFileTypes: true })) {
    if (CLEAN_KEEP.has(entry.name.toLowerCase())) continue;
    fs.rmSync(path.join(publicDir, entry.name), { recursive: true, force: true });
    removed.push(entry.name);
  }
  return removed;
};

const main = () => {
  let parsed;
  try {
    parsed = parseArgs(process.argv.slice(2));
  } catch (err) {
    console.error(`[extract-bundle] ${err.message}`);
    process.exitCode = 1;
    return;
  }
  const { opts, inputs } = parsed;
  if (opts.help) {
    printHelp();
    return;
  }
  if (inputs.length === 0 && !opts.download && !opts.bgm) {
    console.error("[extract-bundle] Missing <inputPath...>, --download <charId>, or --bgm <track>. Run with --help for usage.");
    process.exitCode = 1;
    return;
  }

  let baadExe = null;
  let baaxExe = null;
  const needsBaad = Boolean(opts.download || opts.bgm);
  if (needsBaad) {
    baadExe = resolveExecutable("baad.exe", opts.baadDir);
    if (opts.download) baaxExe = resolveExecutable("baax.exe", opts.baadDir);
    if (!baadExe || (opts.download && !baaxExe)) {
      console.error(
        `[extract-bundle] baad.exe / baax.exe not found (baad=${baadExe || "missing"}, baax=${baaxExe || "missing"}).\n` +
          `Place them in ~/Downloads/BAAD/ or ./tools/BAAD/, or pass --baad-dir <dir> / set BAAD_DIR.`
      );
      process.exitCode = 1;
      return;
    }
  }

  const resolvedInputs = inputs.map((p) => path.resolve(p));
  const missing = resolvedInputs.filter((p) => !fs.existsSync(p));
  if (missing.length > 0) {
    console.error(`[extract-bundle] Input path not found: ${missing[0]}`);
    process.exitCode = 1;
    return;
  }

  const directFiles = [];
  const cliInputs = [];
  for (const p of resolvedInputs) {
    if (fs.statSync(p).isDirectory()) {
      const dirFiles = walkFiles(p);
      const hasBundle = dirFiles.some((f) => /\.bundle$/i.test(f));
      const hasExtracted = dirFiles.some((f) => /\.(skel(\.bytes)?|atlas(\.txt)?|json|ogg)$/i.test(f));
      if (!hasBundle && hasExtracted) {
        directFiles.push(...dirFiles);
        continue;
      }
      directFiles.push(...dirFiles.filter((f) => /\.ogg$/i.test(f)));
      cliInputs.push(p);
    } else if (/\.ogg$/i.test(p)) {
      directFiles.push(p);
    } else {
      cliInputs.push(p);
    }
  }

  let cliPath = null;
  const needsCli = cliInputs.length > 0 || Boolean(opts.download);
  if (needsCli) {
    cliPath = resolveCliPath(opts.cli);
    if (!cliPath) {
      console.error(
        `[extract-bundle] AssetStudio.CLI.exe not found.\n` +
          `Download AssetStudioCLI ZIP from Razviar/assetstudio Releases, extract to ./tools/AssetStudioCLI/,\n` +
          `or pass --cli <path> / set ASSETSTUDIO_CLI.`
      );
      process.exitCode = 1;
      return;
    }
  }

  if (opts.clean && !opts.dryRun) {
    const removed = cleanPublicDir();
    console.log(
      `[extract-bundle] cleaned public/ (${removed.length} item(s) removed; kept masks/, js/, css/, glitter.json, bokeh.json)`
    );
  }

  const tempDir = needsCli || needsBaad ? fs.mkdtempSync(path.join(os.tmpdir(), "ba-bundle-")) : null;
  try {
    if (needsBaad) {
      const baadOutDir = path.join(tempDir, "baad_out");
      const baadVocDir = path.join(tempDir, "baad_voc");
      fs.mkdirSync(baadOutDir, { recursive: true });
      fs.mkdirSync(baadVocDir, { recursive: true });

      const runBaad = (extraArgs, label) => {
        console.log(`[extract-bundle] Downloading ${label}...`);
        const res = spawnSync(
          baadExe,
          ["download", opts.server, "--platform", opts.platform, ...extraArgs, "--output", baadOutDir],
          { stdio: "inherit", cwd: path.dirname(baadExe) }
        );
        if (res.error || res.status !== 0) {
          throw new Error(`baad.exe failed (${label}): ${res.error?.message || `exit ${res.status}`}`);
        }
      };

      try {
        if (opts.download) {
          const charId = opts.download.trim();
          const charLower = charId.toLowerCase();
          const charUpper = charId.toUpperCase();

          runBaad(
            ["--assets", "--filter", `spinelobbies-${charLower}_home`, "--filter-method", "contains-ignore-case"],
            `Memorial Lobby AssetBundles for ${charUpper}`
          );
          const assetBundlesDir = path.join(baadOutDir, "AssetBundles");
          const hasHomeBundles =
            fs.existsSync(assetBundlesDir) && walkFiles(assetBundlesDir).some((f) => /\.bundle$/i.test(f));
          if (!hasHomeBundles) {
            runBaad(
              ["--assets", "--filter", `spinelobbies-${charLower}`, "--filter-method", "contains-ignore-case"],
              `Memorial Lobby AssetBundles (fallback) for ${charUpper}`
            );
          }

          runBaad(
            ["--media", "--filter", `JP_${charUpper}.zip`, "--filter-method", "contains-ignore-case"],
            `JP Voice Media for ${charUpper}`
          );
        }

        if (opts.bgm) {
          const rawBgm = opts.bgm.trim();
          const numMatch = rawBgm.match(/(\d+)/);
          const bgmFilter = numMatch
            ? `Theme_${numMatch[1]}.ogg`
            : rawBgm.toLowerCase().endsWith(".ogg")
              ? rawBgm
              : `${rawBgm}.ogg`;
          runBaad(
            ["--media", "--filter", bgmFilter, "--filter-method", "contains-ignore-case"],
            `BGM (${bgmFilter})`
          );
        }
      } catch (err) {
        console.error(`[extract-bundle] ${err.message}`);
        process.exitCode = 1;
        return;
      }

      const assetBundlesDir = path.join(baadOutDir, "AssetBundles");
      if (fs.existsSync(assetBundlesDir) && walkFiles(assetBundlesDir).some((f) => /\.bundle$/i.test(f))) {
        cliInputs.push(assetBundlesDir);
      }

      const mediaDir = path.join(baadOutDir, "MediaResources");
      if (fs.existsSync(mediaDir)) {
        const mediaFiles = walkFiles(mediaDir);
        const voiceZips = mediaFiles.filter((f) => /\.zip$/i.test(f));
        for (const zipPath of voiceZips) {
          console.log(`[extract-bundle] Extracting voice archive: ${path.basename(zipPath)}`);
          const res = spawnSync(baaxExe, ["extract", "media", "--input", zipPath, "--output", baadVocDir], {
            stdio: "inherit",
            cwd: path.dirname(baaxExe),
          });
          if (res.error || res.status !== 0) {
            console.error(
              `[extract-bundle] baax.exe failed on ${zipPath}: ${res.error?.message || `exit ${res.status}`}`
            );
            process.exitCode = res.status || 1;
            return;
          }
        }
        directFiles.push(...mediaFiles.filter((f) => /\.ogg$/i.test(f)));
      }
      if (fs.existsSync(baadVocDir)) {
        directFiles.push(...walkFiles(baadVocDir).filter((f) => /\.ogg$/i.test(f)));
      }
    }

    const cliOutDirs = [];
    for (let i = 0; i < cliInputs.length; i++) {
      const outSubDir = path.join(tempDir, `in_${i}`);
      fs.mkdirSync(outSubDir, { recursive: true });
      cliOutDirs.push(outSubDir);
      const res = spawnSync(
        cliPath,
        [
          cliInputs[i],
          outSubDir,
          "--game",
          opts.game,
          "--types",
          "TextAsset",
          "--types",
          "Texture2D",
          "--types",
          "MonoBehaviour",
          "--group_assets",
          "ByType",
          "--overwrite",
          "--allow_duplicates",
        ],
        { stdio: "inherit" }
      );
      if (res.error || res.status !== 0) {
        console.error(
          `[extract-bundle] AssetStudio.CLI.exe failed on ${cliInputs[i]}: ${res.error?.message || `exit ${res.status}`}`
        );
        process.exitCode = res.status || 1;
        return;
      }
    }

    const files = [...directFiles, ...cliOutDirs.flatMap((d) => walkFiles(d))];
    const spine = new Map();
    const effects = new Map();
    const mixin = new Map();
    const textures = new Map();
    const voice = new Map();
    const bgm = new Map();
    const pngIndex = new Map();
    const atlasSources = [];
    let skipped = 0;

    for (const file of files) {
      const base = path.basename(file);
      const lower = base.toLowerCase();

      if (lower.endsWith(".skel.bytes") || lower.endsWith(".skel")) {
        const name = lower.endsWith(".skel.bytes") ? base.slice(0, -6) : base;
        if (!spine.has(name.toLowerCase())) spine.set(name.toLowerCase(), { src: file, dest: path.join(publicDir, name) });
      } else if (lower.endsWith(".atlas.txt") || lower.endsWith(".atlas")) {
        const name = lower.endsWith(".atlas.txt") ? base.slice(0, -4) : base;
        if (!spine.has(name.toLowerCase())) {
          spine.set(name.toLowerCase(), { src: file, dest: path.join(publicDir, name) });
          atlasSources.push(file);
        }
      } else if (lower.endsWith(".png")) {
        if (!pngIndex.has(lower)) pngIndex.set(lower, file);
      } else if (lower.endsWith(".json")) {
        const stem = base.slice(0, -5).toLowerCase();
        const obj = parseJsonSafe(file);
        const mName = typeof obj?.m_Name === "string" ? obj.m_Name.trim().toLowerCase() : "";
        const canonicalEffect = EFFECTS.get(stem) || EFFECTS.get(mName);
        if (canonicalEffect) {
          const outName = `${canonicalEffect}.json`;
          if (!effects.has(outName)) {
            effects.set(outName, { src: file, dest: path.join(publicDir, "effects", outName) });
          }
        } else if (
          obj &&
          ((typeof obj.ClipName === "string" && obj.ClipName.trim().length > 0) ||
            (Array.isArray(obj.m_Clips) &&
              obj.m_Clips.length > 0 &&
              (/^control track/i.test(stem) ||
                /^control track/i.test(mName) ||
                obj.m_Clips.some(
                  (c) =>
                    typeof c?.m_DisplayName === "string" &&
                    (/^FX_All_Intro/i.test(c.m_DisplayName) || /\bintro\b/i.test(c.m_DisplayName))
                ))))
        ) {
          const isTimelineClips = !(typeof obj.ClipName === "string" && obj.ClipName.trim().length > 0);
          let outBase = base;
          let outKey = lower;
          if (mixin.has(outKey) && isTimelineClips) {
            const ext = path.extname(base);
            const rawStem = base.slice(0, -ext.length);
            let n = 2;
            while (mixin.has(`${rawStem}_${n}${ext}`.toLowerCase())) n++;
            outBase = `${rawStem}_${n}${ext}`;
            outKey = outBase.toLowerCase();
          }
          if (!mixin.has(outKey)) mixin.set(outKey, { src: file, dest: path.join(publicDir, "mixin", outBase) });
        } else {
          skipped++;
        }
      } else if (lower.endsWith(".ogg")) {
        const bgmMatch = base.match(/^(?:Track|Theme)_(\d+)\.ogg$/i);
        if (/^.+_memoriallobby_.+\.ogg$/i.test(base)) {
          if (!voice.has(lower)) voice.set(lower, { src: file, dest: path.join(publicDir, "voice", base) });
        } else if (bgmMatch) {
          const outName = `Track_${bgmMatch[1]}.ogg`;
          const outKey = outName.toLowerCase();
          if (!bgm.has(outKey)) bgm.set(outKey, { src: file, dest: path.join(publicDir, "bgm", outName) });
        } else {
          skipped++;
        }
      } else {
        skipped++;
      }
    }

    if (atlasSources.length > 0) {
      for (const atlasFile of atlasSources) {
        const lines = fs.readFileSync(atlasFile, "utf8").split(/\r?\n/);
        for (const raw of lines) {
          const line = raw.trim();
          if (!/\.png$/i.test(line)) continue;
          const key = path.basename(line).toLowerCase();
          const src = pngIndex.get(key);
          if (src && !textures.has(key)) {
            textures.set(key, { src, dest: path.join(publicDir, path.basename(line)) });
          }
        }
      }
    } else {
      for (const [key, src] of pngIndex) {
        if (/_home(_\d+)?\.png$/i.test(key)) {
          textures.set(key, { src, dest: path.join(publicDir, path.basename(src)) });
        }
      }
    }
    skipped += pngIndex.size - textures.size;

    const copies = [...spine.values(), ...textures.values(), ...effects.values(), ...mixin.values(), ...voice.values(), ...bgm.values()];
    if (!opts.dryRun) {
      for (const { src, dest } of copies) {
        fs.mkdirSync(path.dirname(dest), { recursive: true });
        fs.copyFileSync(src, dest);
      }
    }

    const tag = opts.dryRun ? " (dry-run)" : "";
    const inputCount = resolvedInputs.length + (opts.download ? 1 : 0) + (opts.bgm ? 1 : 0);
    console.log(
      `[extract-bundle] inputs=${inputCount} spine=${spine.size} textures=${textures.size} effects=${effects.size} mixin=${mixin.size} voice=${voice.size} bgm=${bgm.size} skipped=${skipped}${tag}`
    );
    for (const { dest } of copies) {
      console.log(`  ${path.relative(rootDir, dest).replaceAll("\\", "/")}`);
    }

    if (opts.init && !opts.dryRun) {
      const initArgs = [path.join(__dirname, "init-char.mjs"), ...(opts.force ? ["--force"] : [])];
      const initRes = spawnSync(process.execPath, initArgs, { stdio: "inherit" });
      if (initRes.error || initRes.status !== 0) {
        process.exitCode = initRes.status || 1;
      }
    }
  } finally {
    if (tempDir) {
      if (opts.keepTemp) {
        console.log(`[extract-bundle] temp kept: ${tempDir}`);
      } else {
        fs.rmSync(tempDir, { recursive: true, force: true });
      }
    }
  }
};

main();
