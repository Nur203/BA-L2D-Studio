// Blue Archive 1:1 Transition Engine (Arona & Plana)
// 4-piece segmented Schale "S", unified Halo, 12 edge-entering additive glass shards,
// 60° equilateral low-poly mesh, and 3-subphase vertical squash-to-slit Reveal.

const COVER_DURATION = 650;
const REVEAL_DURATION = 620;
const SHARD_CORNER_RADIUS = 0.04; // 0 = sharp, 0.04 = subtle rounded, 0.15-0.35 = very rounded

const SCHALE_PIECES = [
  [[-31.75, -82.50], [31.75, -82.50], [46.24, -57.40], [-46.24, -57.40]],
  [[16.00, -54.80], [47.51, -54.80], [31.75, -27.50]],
  [[-15.88, -54.80], [15.24, -0.90], [-0.64, 26.60], [-31.75, -27.30]],
  [
    [16.52, 1.30], [47.63, 55.00], [31.75, 82.50], [-31.75, 82.50],
    [-47.63, 55.00], [-31.75, 27.50], [-15.88, 55.00], [15.88, 55.00], [0.64, 28.80],
  ],
];

const THEMES = {
  arona: {
    name: "arona",
    meshC0: [142, 212, 255],
    meshC1: [188, 230, 255],
    meshC2: [223, 244, 255],
    centerLift: 24,
    facetSpread: 7.5,
    centerGlowRgba0: "rgba(255, 255, 255, 0.34)",
    centerGlowRgba1: "rgba(218, 244, 255, 0.14)",
    bloomRgb: [236, 250, 255],
    haloAura: "#4eb8ff",
    haloStops: ["#76cdff", "#dff6ff", "#60c4ff"],
    sGlow: "#4eb8ff",
    ghostSFill: "rgba(110, 200, 255, 0.50)",
    ghostHaloStroke: "rgba(155, 224, 255, 0.44)",
    slitBg:
      "linear-gradient(180deg, rgba(142, 212, 255, 0.96) 0%, rgba(255, 255, 255, 1) 46%, rgba(235, 249, 255, 1) 54%, rgba(166, 227, 255, 0.96) 100%)",
    shardPalettes: {
      cool: { c0: [118, 200, 255], c1: [186, 232, 255] },
      heroLight: { c0: [216, 242, 255], c1: [252, 255, 255] },
      pureWhite: { c0: [236, 250, 255], c1: [255, 255, 255] },
      accentBig: { c0: [92, 192, 255], c1: [184, 234, 255] },
      accentSmall: { c0: [72, 184, 255], c1: [158, 224, 255] },
      softMid: { c0: [158, 220, 255], c1: [220, 244, 255] },
      blushWhite: { c0: [232, 248, 255], c1: [255, 255, 255] },
    },
  },
  plana: {
    name: "plana",
    meshC0: [204, 206, 248],
    meshC1: [225, 217, 247],
    meshC2: [241, 220, 241],
    centerLift: 20,
    facetSpread: 6.5,
    centerGlowRgba0: "rgba(255, 246, 254, 0.34)",
    centerGlowRgba1: "rgba(247, 218, 240, 0.14)",
    bloomRgb: [252, 246, 255],
    haloAura: "#f7b7da",
    haloStops: ["#f9d4ec", "#ffeff9", "#f8cde8"],
    sGlow: "#f7b7da",
    ghostSFill: "rgba(240, 162, 194, 0.52)",
    ghostHaloStroke: "rgba(248, 196, 222, 0.42)",
    slitBg:
      "linear-gradient(180deg, rgba(217, 214, 250, 0.96) 0%, rgba(255, 255, 255, 1) 46%, rgba(255, 242, 250, 1) 54%, rgba(247, 214, 234, 0.96) 100%)",
    shardPalettes: {
      cool: { c0: [176, 192, 252], c1: [214, 220, 255] },
      heroLight: { c0: [218, 212, 255], c1: [246, 242, 255] },
      pureWhite: { c0: [232, 234, 255], c1: [255, 255, 255] },
      accentBig: { c0: [255, 164, 196], c1: [255, 216, 232] },
      accentSmall: { c0: [255, 152, 208], c1: [255, 210, 236] },
      softMid: { c0: [208, 202, 252], c1: [238, 230, 255] },
      blushWhite: { c0: [255, 226, 240], c1: [255, 252, 255] },
    },
  },
};

export function createBaTransition(root) {
  const stage = root.querySelector("#ba-stage");
  const canvas = root.querySelector("#ba-canvas");
  const slitGlow = root.querySelector("#ba-slit-glow");
  const logoWrap = root.querySelector("#ba-logo-wrap");
  const haloGroup = root.querySelector("#ba-halo-group");
  const sGroup = root.querySelector("#ba-s-group");
  const haloAura = root.querySelector("#ba-halo-aura");
  const haloStop0 = root.querySelector("#ba-halo-stop-0");
  const haloStop1 = root.querySelector("#ba-halo-stop-1");
  const haloStop2 = root.querySelector("#ba-halo-stop-2");
  const sGlowFlood = root.querySelector("#ba-s-glow-flood");
  const ctx = canvas.getContext("2d", { alpha: true });

  let activeThemeName = "arona";
  let activeTheme = THEMES.arona;

  let state = "idle";
  let rafId = 0;
  let phaseStartTime = 0;
  let pendingResolve = null;

  let vw = 0;
  let vh = 0;
  let dpr = 1;
  let meshTriangles = [];
  let shards = [];
  let sparks = [];

  function createRng(seed) {
    let a = seed >>> 0;
    return () => {
      a |= 0;
      a = (a + 0x6d2b79f5) | 0;
      let t = Math.imul(a ^ (a >>> 15), 1 | a);
      t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
      return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
  }

  const clamp01 = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
  const lerp = (a, b, t) => a + (b - a) * t;
  const smoothstep = (e0, e1, x) => {
    const t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3 - 2 * t);
  };
  const easeOutCubic = (t) => 1 - Math.pow(1 - t, 3);
  const easeOutQuart = (t) => 1 - Math.pow(1 - t, 4);
  const easeInCubic = (t) => t * t * t;
  const easeInQuad = (t) => t * t;
  const easeOutQuad = (t) => 1 - (1 - t) * (1 - t);
  const easeInOutCubic = (t) =>
    t < 0.5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2;

  function sampleThemeMeshColor(nx, ny, theme) {
    const d = clamp01(nx * 0.34 + ny * 0.66);
    let r, g, b;
    if (d < 0.5) {
      const t = d * 2;
      r = lerp(theme.meshC0[0], theme.meshC1[0], t);
      g = lerp(theme.meshC0[1], theme.meshC1[1], t);
      b = lerp(theme.meshC0[2], theme.meshC1[2], t);
    } else {
      const t = (d - 0.5) * 2;
      r = lerp(theme.meshC1[0], theme.meshC2[0], t);
      g = lerp(theme.meshC1[1], theme.meshC2[1], t);
      b = lerp(theme.meshC1[2], theme.meshC2[2], t);
    }
    const dx = (nx - 0.5) * 1.35;
    const dy = (ny - 0.5) * 1.50;
    const lift = Math.max(0, 1 - Math.hypot(dx, dy)) * theme.centerLift;
    return [
      Math.min(255, r + lift),
      Math.min(255, g + lift),
      Math.min(255, b + lift),
    ];
  }

  function applyThemeVisuals() {
    const th = activeTheme;
    if (haloAura) haloAura.setAttribute("stroke", th.haloAura);
    if (haloStop0) haloStop0.setAttribute("stop-color", th.haloStops[0]);
    if (haloStop1) haloStop1.setAttribute("stop-color", th.haloStops[1]);
    if (haloStop2) haloStop2.setAttribute("stop-color", th.haloStops[2]);
    if (sGlowFlood) sGlowFlood.setAttribute("flood-color", th.sGlow);
    if (slitGlow) slitGlow.style.background = th.slitBg;
  }

  function buildMesh() {
    const rng = createRng(20261222);
    const side = Math.max(185, Math.min(360, vh / 2.75));
    const rowH = side * 0.8660254;
    const cols = Math.ceil(vw / side) + 2;
    const rows = Math.ceil(vh / rowH) + 2;

    const offsetX = -side;
    const offsetY = -rowH * 0.45;
    const grid = [];

    for (let r = 0; r <= rows; r++) {
      const pts = [];
      const shift = r & 1 ? side * 0.5 : 0;
      const y = offsetY + r * rowH;
      for (let c = 0; c <= cols; c++) {
        pts.push({ x: offsetX + c * side + shift, y });
      }
      grid.push(pts);
    }

    const tris = [];
    for (let r = 0; r < rows; r++) {
      const rowA = grid[r];
      const rowB = grid[r + 1];
      const odd = (r & 1) !== 0;

      for (let c = 0; c < cols; c++) {
        const a = rowA[c];
        const b = rowA[c + 1];
        const d = rowB[c];
        const e = rowB[c + 1];
        const pair = odd ? [[a, e, d], [a, b, e]] : [[a, b, d], [b, e, d]];

        for (let i = 0; i < 2; i++) {
          const [p0, p1, p2] = pair[i];
          const cx = (p0.x + p1.x + p2.x) / 3;
          const cy = (p0.y + p1.y + p2.y) / 3;
          tris.push({
            x0: p0.x, y0: p0.y,
            x1: p1.x, y1: p1.y,
            x2: p2.x, y2: p2.y,
            nx: cx / Math.max(1, vw),
            ny: cy / Math.max(1, vh),
            deltaSeed: rng() - 0.48,
            phase: rng() * Math.PI * 2,
            r: 0, g: 0, b: 0,
          });
        }
      }
    }
    meshTriangles = tris;
    recolorMesh();
  }

  function recolorMesh() {
    const th = activeTheme;
    for (let i = 0; i < meshTriangles.length; i++) {
      const tri = meshTriangles[i];
      const [br, bg, bb] = sampleThemeMeshColor(tri.nx, tri.ny, th);
      const delta = tri.deltaSeed * th.facetSpread;
      tri.r = Math.max(0, Math.min(255, br + delta));
      tri.g = Math.max(0, Math.min(255, bg + delta));
      tri.b = Math.max(0, Math.min(255, bb + delta));
    }
  }

  function buildShards() {
    const unitH = vh;
    const spec = [
      { sx: -0.14, sy: 0.24, ex: 0.160, ey: 0.330, r: 0.265, rotS: -0.34, rotE: -0.09, spin: 0.14, delay: 0.00, alpha: 0.68, palKey: "cool" },
      { sx: 0.26, sy: -0.22, ex: 0.332, ey: 0.085, r: 0.165, rotS: 3.24, rotE: 2.92, spin: -0.16, delay: 0.01, alpha: 0.64, palKey: "cool" },
      { sx: 0.58, sy: -0.22, ex: 0.552, ey: 0.068, r: 0.160, rotS: 2.82, rotE: 3.12, spin: 0.14, delay: 0.01, alpha: 0.80, palKey: "pureWhite" },
      { sx: 0.86, sy: -0.20, ex: 0.635, ey: 0.235, r: 0.258, rotS: 2.48, rotE: 1.66, spin: -0.18, delay: 0.00, alpha: 0.78, palKey: "accentBig" },
      { sx: 1.10, sy: -0.12, ex: 0.818, ey: 0.165, r: 0.238, rotS: 2.52, rotE: 2.86, spin: 0.14, delay: 0.02, alpha: 0.58, palKey: "cool" },
      { sx: 1.08, sy: 0.56, ex: 0.600, ey: 0.462, r: 0.142, rotS: 3.28, rotE: 2.90, spin: -0.18, delay: 0.03, alpha: 0.74, palKey: "softMid" },
      { sx: 0.86, sy: 1.10, ex: 0.528, ey: 0.668, r: 0.112, rotS: 1.24, rotE: 1.62, spin: 0.20, delay: 0.02, alpha: 0.84, palKey: "accentSmall" },
      { sx: -0.10, sy: 1.06, ex: 0.312, ey: 0.630, r: 0.335, rotS: 3.60, rotE: 3.26, spin: -0.14, delay: 0.00, alpha: 0.80, palKey: "heroLight" },
      { sx: -0.12, sy: 1.14, ex: 0.162, ey: 0.845, r: 0.195, rotS: 2.54, rotE: 2.88, spin: 0.14, delay: 0.02, alpha: 0.82, palKey: "blushWhite" },
      { sx: 0.42, sy: 1.20, ex: 0.402, ey: 0.895, r: 0.205, rotS: 0.14, rotE: 0.42, spin: 0.16, delay: 0.03, alpha: 0.68, palKey: "softMid" },
      { sx: 0.74, sy: 1.22, ex: 0.702, ey: 0.915, r: 0.215, rotS: -0.02, rotE: -0.28, spin: -0.14, delay: 0.03, alpha: 0.82, palKey: "blushWhite" },
      { sx: 1.14, sy: 1.18, ex: 0.955, ey: 0.985, r: 0.140, rotS: -0.72, rotE: -0.44, spin: 0.16, delay: 0.05, alpha: 0.52, palKey: "blushWhite" },
    ];

    shards = spec.map((item) => {
      const rad = item.r * unitH;
      const verts = [
        [Math.cos(-Math.PI / 2) * rad, Math.sin(-Math.PI / 2) * rad],
        [Math.cos(-Math.PI / 2 + (Math.PI * 2) / 3) * rad, Math.sin(-Math.PI / 2 + (Math.PI * 2) / 3) * rad],
        [Math.cos(-Math.PI / 2 + (Math.PI * 4) / 3) * rad, Math.sin(-Math.PI / 2 + (Math.PI * 4) / 3) * rad],
      ];
      return {
        startX: item.sx * vw,
        startY: item.sy * vh,
        endX: item.ex * vw,
        endY: item.ey * vh,
        rotStart: item.rotS,
        rotEnd: item.rotE,
        surgeSpin: item.spin,
        delay: item.delay,
        maxAlpha: item.alpha,
        palKey: item.palKey,
        verts,
        radius: rad,
      };
    });

    sparks = [
      { type: "tri", nx: 0.20, ny: 0.19, size: 0.021, alpha: 0.95, delay: 0.02 },
      { type: "cross", nx: 0.40, ny: 0.19, size: 0.015, alpha: 0.92, delay: 0.02 },
      { type: "circle", nx: 0.60, ny: 0.19, size: 0.018, alpha: 0.88, delay: 0.03 },
      { type: "cross", nx: 0.20, ny: 0.47, size: 0.015, alpha: 0.92, delay: 0.03 },
      { type: "tri", nx: 0.40, ny: 0.47, size: 0.019, alpha: 0.95, delay: 0.01 },
      { type: "plus", nx: 0.60, ny: 0.47, size: 0.019, alpha: 0.95, delay: 0.01 },
      { type: "plus", nx: 0.40, ny: 0.77, size: 0.020, alpha: 0.92, delay: 0.02 },
      { type: "cross", nx: 0.60, ny: 0.77, size: 0.016, alpha: 0.90, delay: 0.03 },
      { type: "tri", nx: 0.74, ny: 0.52, size: 0.015, alpha: 0.36, delay: 0.04 },
      { type: "tri", nx: 0.69, ny: 0.69, size: 0.014, alpha: 0.32, delay: 0.04 },
    ];
  }

  function resizeCanvas() {
    vw = window.innerWidth;
    vh = window.innerHeight;
    dpr = Math.min(window.devicePixelRatio || 1, 2);

    canvas.width = Math.max(1, Math.round(vw * dpr));
    canvas.height = Math.max(1, Math.round(vh * dpr));
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

    buildMesh();
    buildShards();

    if (state === "hold" || state === "revealing") {
      ctx.clearRect(0, 0, vw, vh);
      renderMesh(1, performance.now());
    }
  }

  function renderCoverGhostLogo(progress) {
    const fadeIn = smoothstep(0.02, 0.14, progress);
    const fadeOut = 1 - smoothstep(0.30, 0.54, progress);
    const alpha = fadeIn * fadeOut;
    if (alpha <= 0.004) return;

    const boxSize = Math.min(vh * 0.47, vw * 0.64);
    const scaleFactor = (boxSize / 240) * lerp(1.06, 0.98, easeOutCubic(clamp01(progress / 0.54)));

    ctx.save();
    ctx.globalCompositeOperation = "source-over";
    ctx.globalAlpha = alpha;
    ctx.translate(vw * 0.5, vh * 0.5);
    ctx.scale(scaleFactor, scaleFactor);

    ctx.beginPath();
    ctx.arc(0, 0, 106, 0, Math.PI * 2);
    ctx.strokeStyle = activeTheme.ghostHaloStroke;
    ctx.lineWidth = 11;
    ctx.stroke();

    ctx.fillStyle = activeTheme.ghostSFill;
    for (let p = 0; p < SCHALE_PIECES.length; p++) {
      const poly = SCHALE_PIECES[p];
      ctx.beginPath();
      ctx.moveTo(poly[0][0], poly[0][1]);
      for (let i = 1; i < poly.length; i++) {
        ctx.lineTo(poly[i][0], poly[i][1]);
      }
      ctx.closePath();
      ctx.fill();
    }
    ctx.restore();
  }

  function renderMesh(alpha, now) {
    if (alpha <= 0.001) return;
    ctx.save();
    ctx.globalCompositeOperation = "source-over";
    ctx.globalAlpha = alpha;
    ctx.lineJoin = "round";
    ctx.lineWidth = 1.15;

    const t = now * 0.0014;
    for (let i = 0; i < meshTriangles.length; i++) {
      const tri = meshTriangles[i];
      const shimmer = Math.sin(t + tri.phase) * 1.8;
      const r = Math.min(255, Math.max(0, (tri.r + shimmer) | 0));
      const g = Math.min(255, Math.max(0, (tri.g + shimmer) | 0));
      const b = Math.min(255, Math.max(0, (tri.b + shimmer) | 0));
      const fill = `rgb(${r},${g},${b})`;

      ctx.beginPath();
      ctx.moveTo(tri.x0, tri.y0);
      ctx.lineTo(tri.x1, tri.y1);
      ctx.lineTo(tri.x2, tri.y2);
      ctx.closePath();
      ctx.fillStyle = fill;
      ctx.fill();
      ctx.strokeStyle = fill;
      ctx.stroke();
    }

    const rad = Math.max(vw, vh) * 0.48;
    const glow = ctx.createRadialGradient(vw * 0.5, vh * 0.5, 0, vw * 0.5, vh * 0.5, rad);
    glow.addColorStop(0, activeTheme.centerGlowRgba0);
    glow.addColorStop(0.55, activeTheme.centerGlowRgba1);
    glow.addColorStop(1, "rgba(255, 255, 255, 0)");
    ctx.fillStyle = glow;
    ctx.fillRect(0, 0, vw, vh);
    ctx.restore();
  }

  function traceRoundedTriangle(verts, cornerRatio) {
    ctx.beginPath();
    const r = Math.max(0, Math.min(0.45, Number(cornerRatio) || 0));
    if (r <= 0.0001) {
      ctx.moveTo(verts[0][0], verts[0][1]);
      ctx.lineTo(verts[1][0], verts[1][1]);
      ctx.lineTo(verts[2][0], verts[2][1]);
      ctx.closePath();
      return;
    }
    for (let k = 0; k < 3; k++) {
      const prev = verts[(k + 2) % 3];
      const curr = verts[k];
      const next = verts[(k + 1) % 3];
      const dx1 = prev[0] - curr[0];
      const dy1 = prev[1] - curr[1];
      const len1 = Math.hypot(dx1, dy1) || 1;
      const dx2 = next[0] - curr[0];
      const dy2 = next[1] - curr[1];
      const len2 = Math.hypot(dx2, dy2) || 1;
      const d = Math.min(len1, len2) * r;
      const p1x = curr[0] + (dx1 / len1) * d;
      const p1y = curr[1] + (dy1 / len1) * d;
      const p2x = curr[0] + (dx2 / len2) * d;
      const p2y = curr[1] + (dy2 / len2) * d;
      if (k === 0) ctx.moveTo(p1x, p1y);
      else ctx.lineTo(p1x, p1y);
      ctx.quadraticCurveTo(curr[0], curr[1], p2x, p2y);
    }
    ctx.closePath();
  }

  function renderShards(progress) {
    const globalExit = 1 - smoothstep(0.82, 1.0, progress);
    if (globalExit <= 0.001) return;

    const palettes = activeTheme.shardPalettes;
    const cx = vw * 0.5;
    const cy = vh * 0.5;

    const surgeRaw = clamp01((progress - 0.62) / 0.34);
    const surgeE = easeInCubic(surgeRaw);

    ctx.save();
    ctx.globalCompositeOperation = "lighter";

    for (let i = 0; i < shards.length; i++) {
      const s = shards[i];
      const flyT = clamp01((progress - s.delay) / 0.8);
      if (flyT <= 0.001) continue;

      const flyE = easeOutQuart(flyT);
      const peakX = lerp(s.startX, s.endX, flyE);
      const peakY = lerp(s.startY, s.endY, flyE);
      const x = lerp(peakX, cx, surgeE * 0.16);
      const y = lerp(peakY, cy, surgeE * 0.16);

      const flyScale = lerp(0.74, 1.0, easeOutCubic(flyT));
      const scale = flyScale + surgeE * 3.85;

      const rot = lerp(s.rotStart, s.rotEnd, flyE) + surgeE * s.surgeSpin;
      const alpha = s.maxAlpha * smoothstep(0.0, 0.16, flyT) * globalExit;
      if (alpha <= 0.004) continue;

      const pal = palettes[s.palKey];
      const [r0, g0, b0] = pal.c0;
      const [r1, g1, b1] = pal.c1;

      ctx.save();
      ctx.translate(x, y);
      ctx.rotate(rot);
      ctx.scale(scale, scale);
      ctx.globalAlpha = alpha;

      const grad = ctx.createLinearGradient(-s.radius * 0.85, -s.radius * 0.85, s.radius * 0.85, s.radius * 0.85);
      grad.addColorStop(0, `rgba(${r0},${g0},${b0},0.94)`);
      grad.addColorStop(0.62, `rgba(${r1},${g1},${b1},0.88)`);
      grad.addColorStop(1, "rgba(255,255,255,0.82)");

      traceRoundedTriangle(s.verts, SHARD_CORNER_RADIUS);
      ctx.fillStyle = grad;
      ctx.fill();
      ctx.restore();
    }

    const bloomEnv = Math.sin(clamp01((progress - 0.68) / 0.30) * Math.PI);
    if (bloomEnv > 0.005) {
      const [br, bg, bb] = activeTheme.bloomRgb;
      ctx.globalCompositeOperation = "source-over";
      ctx.globalAlpha = bloomEnv * 0.38;
      ctx.fillStyle = `rgb(${br},${bg},${bb})`;
      ctx.fillRect(0, 0, vw, vh);
    }
    ctx.restore();
  }

  function renderSparks(progress) {
    if (progress <= 0.02 || progress >= 0.48) return;
    const minDim = Math.min(vw, vh);

    ctx.save();
    ctx.globalCompositeOperation = "source-over";
    ctx.strokeStyle = "#ffffff";
    ctx.lineWidth = Math.max(1.8, minDim * 0.0028);
    ctx.lineCap = "round";
    ctx.lineJoin = "round";

    for (let i = 0; i < sparks.length; i++) {
      const sp = sparks[i];
      const u = clamp01((progress - sp.delay) / 0.40);
      if (u <= 0 || u >= 1) continue;

      const alpha = Math.sin(u * Math.PI) * sp.alpha;
      const x = sp.nx * vw;
      const y = sp.ny * vh;
      const sz = Math.max(6, sp.size * minDim * lerp(0.92, 1.04, easeOutCubic(u)));

      ctx.save();
      ctx.globalAlpha = alpha;
      ctx.translate(x, y);
      if (sp.type === "cross") ctx.rotate(Math.PI / 4);

      ctx.beginPath();
      if (sp.type === "circle") {
        ctx.arc(0, 0, sz, 0, Math.PI * 2);
      } else if (sp.type === "plus" || sp.type === "cross") {
        ctx.moveTo(-sz, 0);
        ctx.lineTo(sz, 0);
        ctx.moveTo(0, -sz);
        ctx.lineTo(0, sz);
      } else {
        for (let k = 0; k < 3; k++) {
          const a = (k * Math.PI * 2) / 3 - Math.PI / 2;
          const px = Math.cos(a) * sz * 1.15;
          const py = Math.sin(a) * sz * 1.15;
          if (k === 0) ctx.moveTo(px, py);
          else ctx.lineTo(px, py);
        }
        ctx.closePath();
      }
      ctx.stroke();
      ctx.restore();
    }
    ctx.restore();
  }

  function stopLoop() {
    if (rafId) {
      cancelAnimationFrame(rafId);
      rafId = 0;
    }
  }

  function resolvePending() {
    if (pendingResolve) {
      const fn = pendingResolve;
      pendingResolve = null;
      fn();
    }
  }

  function resetStageTransforms() {
    stage.style.transform = "scale3d(1, 1, 1)";
    stage.style.opacity = "1";
    slitGlow.style.opacity = "0";
  }

  function setLogoHoldAppearance() {
    logoWrap.style.opacity = "1";
    logoWrap.style.transform = "scale3d(1, 1, 1)";
    haloGroup.setAttribute("opacity", "1");
    sGroup.setAttribute("opacity", "1");
  }

  const REDUCED_MOTION = Boolean(
    window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches
  );

  function enterHoldLoop() {
    stopLoop();
    state = "hold";
    root.classList.add("ba-active");
    resetStageTransforms();
    setLogoHoldAppearance();
    ctx.clearRect(0, 0, vw, vh);
    renderMesh(1, performance.now());
    if (!REDUCED_MOTION && !document.hidden) {
      rafId = requestAnimationFrame(tick);
    }
  }

  function finishReveal() {
    stopLoop();
    ctx.clearRect(0, 0, vw, vh);
    resetStageTransforms();
    logoWrap.style.opacity = "0";
    logoWrap.style.transform = "scale3d(1, 1, 1)";
    haloGroup.setAttribute("opacity", "0");
    sGroup.setAttribute("opacity", "0");
    root.classList.remove("ba-active");
    state = "idle";
  }

  function onVisibilityChange() {
    if (document.hidden) {
      stopLoop();
    } else if (state !== "idle" && !REDUCED_MOTION && !rafId) {
      rafId = requestAnimationFrame(tick);
    }
  }
  document.addEventListener("visibilitychange", onVisibilityChange);

  function tick(now) {
    if (state === "idle" || document.hidden) {
      rafId = 0;
      return;
    }

    if (state === "covering") {
      const elapsed = now - phaseStartTime;
      const p = clamp01(elapsed / COVER_DURATION);

      ctx.clearRect(0, 0, vw, vh);
      renderCoverGhostLogo(p);

      const meshAlpha = smoothstep(0.72, 0.91, p);
      if (meshAlpha > 0) renderMesh(meshAlpha, now);

      renderShards(p);
      renderSparks(p);

      const holdLogoAlpha = smoothstep(0.76, 0.96, p);
      if (holdLogoAlpha > 0.002) {
        const lockScale = lerp(1.06, 1.0, easeOutCubic(holdLogoAlpha));
        logoWrap.style.opacity = holdLogoAlpha.toFixed(4);
        logoWrap.style.transform = `scale3d(${lockScale.toFixed(4)}, ${lockScale.toFixed(4)}, 1)`;
        sGroup.setAttribute("opacity", "1");
        haloGroup.setAttribute("opacity", "1");
      } else {
        logoWrap.style.opacity = "0";
      }

      if (p >= 1) {
        enterHoldLoop();
        resolvePending();
        return;
      }
    } else if (state === "hold") {
      ctx.clearRect(0, 0, vw, vh);
      renderMesh(1, now);
      const breath = 1 + Math.sin(now * 0.002) * 0.003;
      logoWrap.style.opacity = "1";
      logoWrap.style.transform = `scale3d(${breath.toFixed(4)}, ${breath.toFixed(4)}, 1)`;
    } else if (state === "revealing") {
      const elapsed = now - phaseStartTime;
      const p = clamp01(elapsed / REVEAL_DURATION);

      const squashU = clamp01(elapsed / 155);
      const squashTail = clamp01((elapsed - 155) / 185);
      const localLogoScaleY =
        lerp(1.0, 0.50, easeInCubic(squashU)) * lerp(1.0, 0.54, easeOutQuad(squashTail));
      const localLogoScaleX = lerp(1.0, 1.14, easeOutQuad(squashU));

      const stageV = clamp01((elapsed - 155) / 415);
      let stageScaleY = 1;
      let stageOpacity = 1;

      if (stageV > 0) {
        if (stageV < 0.62) {
          stageScaleY = lerp(1.0, 0.12, easeInOutCubic(stageV / 0.62));
        } else {
          stageScaleY = lerp(0.12, 0.004, easeInQuad((stageV - 0.62) / 0.38));
        }
      }

      if (elapsed > 570) {
        const tail = clamp01((elapsed - 570) / 50);
        stageScaleY = lerp(0.004, 0.0005, easeInQuad(tail));
        stageOpacity = 1 - smoothstep(0.30, 1.0, tail);
      }

      const logoFadeOut = 1 - smoothstep(0.38, 0.56, stageV);
      logoWrap.style.opacity = logoFadeOut.toFixed(4);
      logoWrap.style.transform = `scale3d(${localLogoScaleX.toFixed(4)}, ${localLogoScaleY.toFixed(4)}, 1)`;

      const glowOpacity = smoothstep(0.30, 0.74, stageV) * 0.92;
      slitGlow.style.opacity = glowOpacity.toFixed(4);

      stage.style.transform = `scale3d(1, ${stageScaleY.toFixed(5)}, 1)`;
      stage.style.opacity = Math.max(0, stageOpacity).toFixed(4);

      if (p >= 1) {
        finishReveal();
        resolvePending();
        return;
      }
    }

    rafId = requestAnimationFrame(tick);
  }

  applyThemeVisuals();
  window.addEventListener("resize", resizeCanvas, { passive: true });
  resizeCanvas();

  return {
    get state() {
      return state;
    },
    get theme() {
      return activeThemeName;
    },
    setTheme(themeName) {
      const key = String(themeName || "").toLowerCase();
      if (!THEMES[key]) return activeThemeName;
      activeThemeName = key;
      activeTheme = THEMES[key];
      applyThemeVisuals();
      recolorMesh();
      if (state === "hold" || state === "revealing") {
        ctx.clearRect(0, 0, vw, vh);
        renderMesh(1, performance.now());
      }
      return activeThemeName;
    },
    cover() {
      stopLoop();
      resolvePending();
      if (!vw || !vh) resizeCanvas();

      root.classList.add("ba-active");
      resetStageTransforms();
      logoWrap.style.opacity = "0";
      logoWrap.style.transform = "scale3d(1.06, 1.06, 1)";
      haloGroup.setAttribute("opacity", "0");
      sGroup.setAttribute("opacity", "0");
      ctx.clearRect(0, 0, vw, vh);

      phaseStartTime = performance.now();
      state = "covering";

      return new Promise((resolve) => {
        pendingResolve = resolve;
        rafId = requestAnimationFrame(tick);
      });
    },
    hold() {
      resolvePending();
      if (!vw || !vh) resizeCanvas();
      enterHoldLoop();
      return Promise.resolve();
    },
    stop() {
      stopLoop();
      resolvePending();
    },
    hide() {
      resolvePending();
      finishReveal();
    },
    reveal() {
      if (state === "idle") return Promise.resolve();
      if (REDUCED_MOTION) {
        resolvePending();
        finishReveal();
        return Promise.resolve();
      }
      stopLoop();
      resolvePending();
      if (!vw || !vh) resizeCanvas();

      root.classList.add("ba-active");
      resetStageTransforms();
      ctx.clearRect(0, 0, vw, vh);
      renderMesh(1, performance.now());
      setLogoHoldAppearance();

      phaseStartTime = performance.now();
      state = "revealing";

      return new Promise((resolve) => {
        pendingResolve = resolve;
        rafId = requestAnimationFrame(tick);
      });
    },
    destroy() {
      stopLoop();
      resolvePending();
      document.removeEventListener("visibilitychange", onVisibilityChange);
      window.removeEventListener("resize", resizeCanvas);
    },
  };
}
