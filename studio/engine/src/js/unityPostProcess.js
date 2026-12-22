// src/js/unityPostProcess.js
// Pure WebGL (WebGL1 & WebGL2) URP post-processing controller compatible with spine-webgl-4.2.js.
import { loadJsonCached } from "./effectUtils.js";

const VERTEX_SRC_WEBGL2 = `#version 300 es
precision highp float;
precision highp int;

in vec2 aPosition;
out vec2 vTextureCoord;

void main(void) {
  vTextureCoord = aPosition * 0.5 + 0.5;
  gl_Position = vec4(aPosition, 0.0, 1.0);
}
`;

const FRAGMENT_SRC_WEBGL2 = `#version 300 es
precision highp float;
precision highp int;

in vec2 vTextureCoord;
out vec4 finalColor;

uniform sampler2D uTexture;
uniform vec2 uTexelSize;

// LiftGammaGain
uniform int uUseLGG;
uniform vec4 uLift;
uniform vec4 uGamma;
uniform vec4 uGain;

// ColorAdjustments
uniform int uUseColorAdj;
uniform float uPostExposure;
uniform float uContrast;
uniform vec3 uColorFilter;
uniform float uSaturation;

// ChromaticAberration
uniform int uUseCA;
uniform float uCAIntensity;

// DepthOfField
uniform int uUseDOF;
uniform float uDOFRadius;

// PaniniProjection
uniform int uUsePanini;
uniform float uPaniniDistance;
uniform float uPaniniCrop;

// Linear color space toggle
uniform int uUseLinear;

vec3 srgbToLinear(vec3 c) {
  c = max(c, vec3(0.0));
  return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec3 linearToSrgb(vec3 c) {
  c = max(c, vec3(0.0));
  return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

vec2 applyPanini(vec2 uv) {
  vec2 centered = uv * 2.0 - 1.0;
  float d = uPaniniDistance;
  float s = (d + 1.0) / (d + cos(centered.x * 0.785398));
  vec2 proj = centered * mix(1.0, s, 0.35);
  if (uPaniniCrop > 0.0) {
    float edgeScale = mix(1.0, (d + 1.0) / (d + 0.707106), 0.35 * uPaniniCrop);
    proj /= edgeScale;
  }
  return proj * 0.5 + 0.5;
}

vec4 sampleScene(vec2 uv) {
  vec2 cUv = clamp(uv, vec2(0.0), vec2(1.0));
  return texture(uTexture, cUv);
}

vec4 applyDOF(vec2 uv) {
  vec4 center = sampleScene(uv);
  if (uUseDOF == 0 || uDOFRadius <= 0.0001) {
    return center;
  }
  vec2 stepUv = uTexelSize * uDOFRadius;
  vec4 acc = center * 4.0;
  acc += (sampleScene(uv + vec2(stepUv.x, 0.0)) + sampleScene(uv - vec2(stepUv.x, 0.0))) * 2.0;
  acc += (sampleScene(uv + vec2(0.0, stepUv.y)) + sampleScene(uv - vec2(0.0, stepUv.y))) * 2.0;
  acc += sampleScene(uv + vec2(stepUv.x, stepUv.y));
  acc += sampleScene(uv - vec2(stepUv.x, stepUv.y));
  acc += sampleScene(uv + vec2(stepUv.x, -stepUv.y));
  acc += sampleScene(uv - vec2(stepUv.x, -stepUv.y));
  return acc / 16.0;
}

vec3 applyUnityLGG(vec3 col) {
  vec3 liftVec = (uLift.rgb - 1.0) + vec3(uLift.w);
  vec3 gainVec = max(uGain.rgb + vec3(uGain.w), vec3(0.0));
  vec3 gammaVec = max(uGamma.rgb + vec3(uGamma.w), vec3(0.01));

  col = col * gainVec + liftVec;
  col = max(col, vec3(0.0));
  if (any(greaterThan(abs(gammaVec - vec3(1.0)), vec3(0.0005)))) {
    col = pow(col, 1.0 / gammaVec);
  }
  return col;
}

void main(void) {
  vec2 uv = vTextureCoord;

  if (uUsePanini == 1) {
    uv = clamp(applyPanini(uv), vec2(0.0), vec2(1.0));
  }

  vec4 texel;
  if (uUseCA == 1 && uCAIntensity > 0.0001) {
    vec2 coords = uv * 2.0 - 1.0;
    vec2 dir = coords * dot(coords, coords) * uCAIntensity * 0.012;
    vec2 uvR = uv - dir;
    vec2 uvB = uv + dir;
    vec4 gb = applyDOF(uv);
    float r = sampleScene(uvR).r;
    float b = sampleScene(uvB).b;
    texel = vec4(r, gb.g, b, gb.a);
  } else {
    texel = applyDOF(uv);
  }

  vec3 rgb = texel.rgb;
  if (uUseLinear == 1) {
    rgb = srgbToLinear(rgb);
  }

  if (uUseColorAdj == 1) {
    rgb *= exp2(uPostExposure);
    rgb *= uColorFilter;
    float c = (uContrast / 100.0) + 1.0;
    float mid = uUseLinear == 1 ? 0.21763764 : 0.5;
    rgb = (rgb - mid) * c + mid;
    float luma = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
    float sat = (uSaturation / 100.0) + 1.0;
    rgb = mix(vec3(luma), rgb, sat);
  }

  if (uUseLGG == 1) {
    rgb = applyUnityLGG(rgb);
  }

  if (uUseLinear == 1) {
    rgb = linearToSrgb(rgb);
  }

  float ign = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  rgb += (ign - 0.5) * (1.5 / 255.0);

  finalColor = vec4(clamp(rgb, 0.0, 1.0), texel.a);
}
`;

const VERTEX_SRC_WEBGL1 = `
precision highp float;

attribute vec2 aPosition;
varying vec2 vTextureCoord;

void main(void) {
  vTextureCoord = aPosition * 0.5 + 0.5;
  gl_Position = vec4(aPosition, 0.0, 1.0);
}
`;

const FRAGMENT_SRC_WEBGL1 = `
precision highp float;

varying vec2 vTextureCoord;

uniform sampler2D uTexture;
uniform vec2 uTexelSize;

// LiftGammaGain
uniform int uUseLGG;
uniform vec4 uLift;
uniform vec4 uGamma;
uniform vec4 uGain;

// ColorAdjustments
uniform int uUseColorAdj;
uniform float uPostExposure;
uniform float uContrast;
uniform vec3 uColorFilter;
uniform float uSaturation;

// ChromaticAberration
uniform int uUseCA;
uniform float uCAIntensity;

// DepthOfField
uniform int uUseDOF;
uniform float uDOFRadius;

// PaniniProjection
uniform int uUsePanini;
uniform float uPaniniDistance;
uniform float uPaniniCrop;

// Linear color space toggle
uniform int uUseLinear;

vec3 srgbToLinear(vec3 c) {
  c = max(c, vec3(0.0));
  return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec3 linearToSrgb(vec3 c) {
  c = max(c, vec3(0.0));
  return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

vec2 applyPanini(vec2 uv) {
  vec2 centered = uv * 2.0 - 1.0;
  float d = uPaniniDistance;
  float s = (d + 1.0) / (d + cos(centered.x * 0.785398));
  vec2 proj = centered * mix(1.0, s, 0.35);
  if (uPaniniCrop > 0.0) {
    float edgeScale = mix(1.0, (d + 1.0) / (d + 0.707106), 0.35 * uPaniniCrop);
    proj /= edgeScale;
  }
  return proj * 0.5 + 0.5;
}

vec4 sampleScene(vec2 uv) {
  vec2 cUv = clamp(uv, vec2(0.0), vec2(1.0));
  return texture2D(uTexture, cUv);
}

vec4 applyDOF(vec2 uv) {
  vec4 center = sampleScene(uv);
  if (uUseDOF == 0 || uDOFRadius <= 0.0001) {
    return center;
  }
  vec2 stepUv = uTexelSize * uDOFRadius;
  vec4 acc = center * 4.0;
  acc += (sampleScene(uv + vec2(stepUv.x, 0.0)) + sampleScene(uv - vec2(stepUv.x, 0.0))) * 2.0;
  acc += (sampleScene(uv + vec2(0.0, stepUv.y)) + sampleScene(uv - vec2(0.0, stepUv.y))) * 2.0;
  acc += sampleScene(uv + vec2(stepUv.x, stepUv.y));
  acc += sampleScene(uv - vec2(stepUv.x, stepUv.y));
  acc += sampleScene(uv + vec2(stepUv.x, -stepUv.y));
  acc += sampleScene(uv - vec2(stepUv.x, -stepUv.y));
  return acc / 16.0;
}

vec3 applyUnityLGG(vec3 col) {
  vec3 liftVec = (uLift.rgb - 1.0) + vec3(uLift.w);
  vec3 gainVec = max(uGain.rgb + vec3(uGain.w), vec3(0.0));
  vec3 gammaVec = max(uGamma.rgb + vec3(uGamma.w), vec3(0.01));

  col = col * gainVec + liftVec;
  col = max(col, vec3(0.0));
  if (any(greaterThan(abs(gammaVec - vec3(1.0)), vec3(0.0005)))) {
    col = pow(col, 1.0 / gammaVec);
  }
  return col;
}

void main(void) {
  vec2 uv = vTextureCoord;

  if (uUsePanini == 1) {
    uv = clamp(applyPanini(uv), vec2(0.0), vec2(1.0));
  }

  vec4 texel;
  if (uUseCA == 1 && uCAIntensity > 0.0001) {
    vec2 coords = uv * 2.0 - 1.0;
    vec2 dir = coords * dot(coords, coords) * uCAIntensity * 0.012;
    vec2 uvR = uv - dir;
    vec2 uvB = uv + dir;
    vec4 gb = applyDOF(uv);
    float r = sampleScene(uvR).r;
    float b = sampleScene(uvB).b;
    texel = vec4(r, gb.g, b, gb.a);
  } else {
    texel = applyDOF(uv);
  }

  vec3 rgb = texel.rgb;
  if (uUseLinear == 1) {
    rgb = srgbToLinear(rgb);
  }

  if (uUseColorAdj == 1) {
    rgb *= exp2(uPostExposure);
    rgb *= uColorFilter;
    float c = (uContrast / 100.0) + 1.0;
    float mid = uUseLinear == 1 ? 0.21763764 : 0.5;
    rgb = (rgb - mid) * c + mid;
    float luma = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
    float sat = (uSaturation / 100.0) + 1.0;
    rgb = mix(vec3(luma), rgb, sat);
  }

  if (uUseLGG == 1) {
    rgb = applyUnityLGG(rgb);
  }

  if (uUseLinear == 1) {
    rgb = linearToSrgb(rgb);
  }

  float ign = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  rgb += (ign - 0.5) * (1.5 / 255.0);

  gl_FragColor = vec4(clamp(rgb, 0.0, 1.0), texel.a);
}
`;

const readProp = (propObj, fallback) => {
  if (!propObj || propObj.m_OverrideState === 0) return fallback;
  return propObj.m_Value !== undefined && propObj.m_Value !== null
    ? propObj.m_Value
    : fallback;
};

function isWebGL2Context(gl) {
  return (
    typeof WebGL2RenderingContext !== "undefined" &&
    gl instanceof WebGL2RenderingContext
  );
}

function compileShader(gl, type, source) {
  const shader = gl.createShader(type);
  if (!shader) {
    throw new Error("Failed to create post-process shader");
  }
  gl.shaderSource(shader, source);
  gl.compileShader(shader);
  if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) {
    const info = gl.getShaderInfoLog(shader);
    gl.deleteShader(shader);
    throw new Error(`Failed to compile post-process shader: ${info}`);
  }
  return shader;
}

function createProgram(gl, vsSource, fsSource) {
  const vs = compileShader(gl, gl.VERTEX_SHADER, vsSource);
  let fs;
  try {
    fs = compileShader(gl, gl.FRAGMENT_SHADER, fsSource);
  } catch (err) {
    gl.deleteShader(vs);
    throw err;
  }
  const program = gl.createProgram();
  if (!program) {
    gl.deleteShader(vs);
    gl.deleteShader(fs);
    throw new Error("Failed to create post-process program");
  }
  gl.attachShader(program, vs);
  gl.attachShader(program, fs);
  gl.linkProgram(program);
  gl.deleteShader(vs);
  gl.deleteShader(fs);
  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) {
    const info = gl.getProgramInfoLog(program);
    gl.deleteProgram(program);
    throw new Error(`Failed to link post-process program: ${info}`);
  }
  return program;
}

const resolvedEffectsBaseDirMap = new Map();

const parseEffectUrl = (url) => {
  const m = String(url || "").match(/^\.?\/?effects\/(?:([^/]+)\/)?([^/]+\.json)$/i);
  if (!m) return null;
  const nestedSid = m[1] || null;
  const fileName = m[2];
  return {
    nestedSid,
    fileName,
    flatBase: "./effects/",
    legacyBase: nestedSid ? `./effects/${nestedSid}/` : null,
  };
};

const loadEffectConfig = async (url) => {
  const parsed = parseEffectUrl(url);
  if (!parsed) return loadJsonCached(url).catch(() => null);
  const { nestedSid, fileName, flatBase, legacyBase } = parsed;
  const cacheKey = nestedSid || "default";
  const cachedBase = resolvedEffectsBaseDirMap.get(cacheKey);
  const candidates = [];
  const addCandidate = (base, targetUrl) => {
    if (!targetUrl || candidates.some((c) => c.url === targetUrl)) return;
    candidates.push({ base, url: targetUrl });
  };
  if (cachedBase) addCandidate(cachedBase, `${cachedBase}${fileName}`);
  addCandidate(flatBase, `${flatBase}${fileName}`);
  if (legacyBase) addCandidate(legacyBase, `${legacyBase}${fileName}`);
  addCandidate(null, url);

  for (const cand of candidates) {
    try {
      const cfg = await loadJsonCached(cand.url);
      if (cfg && typeof cfg === "object" && !Array.isArray(cfg)) {
        if (cand.base) resolvedEffectsBaseDirMap.set(cacheKey, cand.base);
        return cfg;
      }
    } catch (_) {}
  }
  return null;
};

export async function createUnityPostProcessController(
  jsonUrls = [],
  gl,
  width,
  height,
) {
  if (!Array.isArray(jsonUrls) || jsonUrls.length === 0 || !gl) return null;

  let rawConfigs = [];
  try {
    const firstCfg = await loadEffectConfig(jsonUrls[0]);
    const restCfgs =
      jsonUrls.length > 1
        ? await Promise.all(jsonUrls.slice(1).map((url) => loadEffectConfig(url)))
        : [];
    rawConfigs = [firstCfg, ...restCfgs];
  } catch (_) {
    return null;
  }
  if (gl.isContextLost?.() || rawConfigs.every((c) => !c)) return null;

  const byName = {};
  rawConfigs.forEach((cfg) => {
    if (cfg && cfg.m_Name && cfg.m_Enabled !== 0 && cfg.active !== 0) {
      byName[cfg.m_Name] = cfg;
    }
  });

  const lgg = byName["LiftGammaGain"];
  const colorAdj = byName["ColorAdjustments"];
  const ca = byName["ChromaticAberration"];
  const dof = byName["DepthOfField"];
  const panini = byName["PaniniProjection"];

  const liftVal = readProp(lgg?.lift, { x: 1, y: 1, z: 1, w: 0 });
  const gammaVal = readProp(lgg?.gamma, { x: 1, y: 1, z: 1, w: 0 });
  const gainVal = readProp(lgg?.gain, { x: 1, y: 1, z: 1, w: 0 });

  const initialExposure = readProp(colorAdj?.postExposure, 0);
  const contrastVal = readProp(colorAdj?.contrast, 0);
  const colorFilterVal = readProp(colorAdj?.colorFilter, { r: 1, g: 1, b: 1 });
  const targetColorFilter = {
    r: Number(colorFilterVal.r ?? 1),
    g: Number(colorFilterVal.g ?? 1),
    b: Number(colorFilterVal.b ?? 1),
  };
  const isIntroFlashVolume = Number(initialExposure) >= 1.0;
  const saturationVal = readProp(colorAdj?.saturation, 0);

  const caIntensity = readProp(ca?.intensity, 0);
  const paniniDist = readProp(panini?.distance, 0);
  const paniniCrop = readProp(panini?.cropToFit, 0);
  const dofRadius = readProp(dof?.gaussianMaxRadius, 0);

  const isWebGL2 = isWebGL2Context(gl);
  const msaaSamples = isWebGL2
    ? Math.min(2, gl.getParameter(gl.MAX_SAMPLES) || 0)
    : 0;
  const useMsaa = isWebGL2 && msaaSamples > 1;
  // WebGL2 core supports RGBA16F linear filtering without OES_texture_half_float_linear.
  const hdrSupported = isWebGL2 && Boolean(gl.getExtension("EXT_color_buffer_float"));
  // Always use RGBA16F when HDR is enabled (R11F_G11F_B10F caused dark-blue banding / missing alpha).
  let useHdr = hdrSupported;
  let destroyed = false;
  let program = null;
  let posLoc = -1;
  let uniforms = null;
  let vbo = null;
  let fbo = null;
  let msaaFbo = null;
  let msaaColorRb = null;
  let msaaActive = false;
  let texture = null;
  let targetWidth = 0;
  let targetHeight = 0;

  const disposeMsaa = () => {
    if (gl && !gl.isContextLost?.()) {
      if (msaaColorRb) gl.deleteRenderbuffer(msaaColorRb);
      if (msaaFbo) gl.deleteFramebuffer(msaaFbo);
    }
    msaaColorRb = null;
    msaaFbo = null;
    msaaActive = false;
  };

  const resize = (nextW, nextH, forceRealloc = false) => {
    if (destroyed || !gl || gl.isContextLost?.()) return;
    const w = Math.max(1, Math.round(Number(nextW) || 1));
    const h = Math.max(1, Math.round(Number(nextH) || 1));
    if (!forceRealloc && w === targetWidth && h === targetHeight) return;
    targetWidth = w;
    targetHeight = h;

    const allocateTargets = (hdr) => {
      gl.bindTexture(gl.TEXTURE_2D, texture);
      gl.texImage2D(
        gl.TEXTURE_2D,
        0,
        hdr ? gl.RGBA16F : gl.RGBA,
        targetWidth,
        targetHeight,
        0,
        gl.RGBA,
        hdr ? gl.HALF_FLOAT : gl.UNSIGNED_BYTE,
        null,
      );
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);

      gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
      gl.framebufferTexture2D(
        gl.FRAMEBUFFER,
        gl.COLOR_ATTACHMENT0,
        gl.TEXTURE_2D,
        texture,
        0,
      );
      let ok = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
      if (!ok) {
        disposeMsaa();
        return false;
      }
      // Skip 2x MSAA on RGBA16F and when disabled (Eco Mode) to avoid iGPU blit overhead.
      if (useMsaa && !hdr && effectToggles.msaa) {
        if (!msaaFbo) msaaFbo = gl.createFramebuffer();
        if (!msaaColorRb) msaaColorRb = gl.createRenderbuffer();
        gl.bindFramebuffer(gl.FRAMEBUFFER, msaaFbo);
        gl.bindRenderbuffer(gl.RENDERBUFFER, msaaColorRb);
        gl.renderbufferStorageMultisample(
          gl.RENDERBUFFER,
          msaaSamples,
          gl.RGBA8,
          targetWidth,
          targetHeight,
        );
        gl.framebufferRenderbuffer(
          gl.FRAMEBUFFER,
          gl.COLOR_ATTACHMENT0,
          gl.RENDERBUFFER,
          msaaColorRb,
        );
        gl.bindRenderbuffer(gl.RENDERBUFFER, null);
        if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE) {
          msaaActive = true;
        } else {
          console.warn("[postProcess] MSAA FBO incomplete; using non-MSAA target");
          disposeMsaa();
        }
      } else {
        disposeMsaa();
      }
      return true;
    };

    if (useHdr && !allocateTargets(true)) {
      console.warn("[postProcess] RGBA16F FBO incomplete; falling back to RGBA8");
      useHdr = false;
      allocateTargets(false);
    } else if (!useHdr) {
      allocateTargets(false);
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.useProgram(program);
    gl.uniform2f(uniforms.uTexelSize, 1 / targetWidth, 1 / targetHeight);
    gl.useProgram(null);
  };

  try {
    program = createProgram(
      gl,
      isWebGL2 ? VERTEX_SRC_WEBGL2 : VERTEX_SRC_WEBGL1,
      isWebGL2 ? FRAGMENT_SRC_WEBGL2 : FRAGMENT_SRC_WEBGL1,
    );

    posLoc = gl.getAttribLocation(program, "aPosition");
    uniforms = {
      uTexture: gl.getUniformLocation(program, "uTexture"),
      uTexelSize: gl.getUniformLocation(program, "uTexelSize"),
      uUseLGG: gl.getUniformLocation(program, "uUseLGG"),
      uLift: gl.getUniformLocation(program, "uLift"),
      uGamma: gl.getUniformLocation(program, "uGamma"),
      uGain: gl.getUniformLocation(program, "uGain"),
      uUseColorAdj: gl.getUniformLocation(program, "uUseColorAdj"),
      uPostExposure: gl.getUniformLocation(program, "uPostExposure"),
      uContrast: gl.getUniformLocation(program, "uContrast"),
      uColorFilter: gl.getUniformLocation(program, "uColorFilter"),
      uSaturation: gl.getUniformLocation(program, "uSaturation"),
      uUseCA: gl.getUniformLocation(program, "uUseCA"),
      uCAIntensity: gl.getUniformLocation(program, "uCAIntensity"),
      uUseDOF: gl.getUniformLocation(program, "uUseDOF"),
      uDOFRadius: gl.getUniformLocation(program, "uDOFRadius"),
      uUsePanini: gl.getUniformLocation(program, "uUsePanini"),
      uPaniniDistance: gl.getUniformLocation(program, "uPaniniDistance"),
      uPaniniCrop: gl.getUniformLocation(program, "uPaniniCrop"),
      uUseLinear: gl.getUniformLocation(program, "uUseLinear"),
    };

    const quadVertices = new Float32Array([
      -1, -1, 1, -1, -1, 1, -1, 1, 1, -1, 1, 1,
    ]);
    vbo = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.bufferData(gl.ARRAY_BUFFER, quadVertices, gl.STATIC_DRAW);

    fbo = gl.createFramebuffer();
    texture = gl.createTexture();

    resize(width, height);
    gl.useProgram(program);
    gl.uniform1i(uniforms.uTexture, 0);
    gl.uniform4f(
      uniforms.uLift,
      Number(liftVal.x ?? 1),
      Number(liftVal.y ?? 1),
      Number(liftVal.z ?? 1),
      Number(liftVal.w ?? 0),
    );
    gl.uniform4f(
      uniforms.uGamma,
      Number(gammaVal.x ?? 1),
      Number(gammaVal.y ?? 1),
      Number(gammaVal.z ?? 1),
      Number(gammaVal.w ?? 0),
    );
    gl.uniform4f(
      uniforms.uGain,
      Number(gainVal.x ?? 1),
      Number(gainVal.y ?? 1),
      Number(gainVal.z ?? 1),
      Number(gainVal.w ?? 0),
    );
    gl.uniform1f(uniforms.uContrast, Number(contrastVal ?? 0));
    const initFilterW = isIntroFlashVolume ? 0.0 : 1.0;
    gl.uniform3f(
      uniforms.uColorFilter,
      1 + (targetColorFilter.r - 1) * initFilterW,
      1 + (targetColorFilter.g - 1) * initFilterW,
      1 + (targetColorFilter.b - 1) * initFilterW,
    );
    gl.uniform1f(uniforms.uSaturation, Number(saturationVal ?? 0));
    gl.uniform1f(uniforms.uCAIntensity, Number(caIntensity ?? 0));
    gl.uniform1f(uniforms.uPaniniDistance, Number(paniniDist ?? 0));
    gl.uniform1f(uniforms.uPaniniCrop, Number(paniniCrop ?? 0));
    gl.useProgram(null);
  } catch (err) {
    console.warn("[postProcess]", err);
    disposeMsaa();
    if (gl && !gl.isContextLost?.()) {
      if (texture) gl.deleteTexture(texture);
      if (fbo) gl.deleteFramebuffer(fbo);
      if (vbo) gl.deleteBuffer(vbo);
      if (program) gl.deleteProgram(program);
    }
    texture = null;
    fbo = null;
    vbo = null;
    program = null;
    uniforms = null;
    return null;
  }

  let currentPostExposure = 0.0;
  let currentDofRadius = 0.0;
  let currentColorFilterWeight = isIntroFlashVolume ? 0.0 : 1.0;
  let lastUploadedExposure = NaN;
  let lastUploadedDof = NaN;
  let lastUploadedFilterR = NaN;
  let lastUploadedFilterG = NaN;
  let lastUploadedFilterB = NaN;
  let introAnimFrame = null;
  let introPaused = false;
  let introStartTime = 0;
  let introDurationMs = 1400;
  let introPeakExposure = 0;
  let introPeakBlur = 0;
  let introPausedAt = 0;

  const effectToggles = {
    chromaticAberration: true,
    colorAdjustments: true,
    depthOfField: true,
    liftGammaGain: true,
    paniniProjection: true,
    linearColorSpace: true,
    hdrBuffer: true,
    msaa: true,
  };

  const syncToggleUniforms = () => {
    if (destroyed || !gl || gl.isContextLost?.()) return;
    gl.useProgram(program);
    gl.uniform1i(uniforms.uUseLGG, lgg && effectToggles.liftGammaGain ? 1 : 0);
    gl.uniform1i(
      uniforms.uUseColorAdj,
      colorAdj && effectToggles.colorAdjustments ? 1 : 0,
    );
    gl.uniform1i(uniforms.uUseCA, ca && effectToggles.chromaticAberration ? 1 : 0);
    gl.uniform1i(uniforms.uUseDOF, dof && effectToggles.depthOfField ? 1 : 0);
    gl.uniform1i(
      uniforms.uUsePanini,
      panini && effectToggles.paniniProjection ? 1 : 0,
    );
    gl.uniform1i(uniforms.uUseLinear, effectToggles.linearColorSpace ? 1 : 0);
    gl.useProgram(null);
  };
  syncToggleUniforms();

  const effectParams = {
    postExposure: Number(initialExposure ?? 0),
    contrast: Number(contrastVal ?? 0),
    saturation: Number(saturationVal ?? 0),
    colorFilter: {
      r: Number(targetColorFilter.r ?? 1),
      g: Number(targetColorFilter.g ?? 1),
      b: Number(targetColorFilter.b ?? 1),
    },
    lift: {
      x: Number(liftVal.x ?? 1),
      y: Number(liftVal.y ?? 1),
      z: Number(liftVal.z ?? 1),
      w: Number(liftVal.w ?? 0),
    },
    gamma: {
      x: Number(gammaVal.x ?? 1),
      y: Number(gammaVal.y ?? 1),
      z: Number(gammaVal.z ?? 1),
      w: Number(gammaVal.w ?? 0),
    },
    gain: {
      x: Number(gainVal.x ?? 1),
      y: Number(gainVal.y ?? 1),
      z: Number(gainVal.z ?? 1),
      w: Number(gainVal.w ?? 0),
    },
    caIntensity: Number(caIntensity ?? 0),
    dofRadius: Number(dofRadius ?? 0),
    paniniDistance: Number(paniniDist ?? 0),
    paniniCrop: Number(paniniCrop ?? 0),
  };
  const initialEffectParamsSnapshot = JSON.parse(JSON.stringify(effectParams));

  const setEffectToggles = (toggles = {}) => {
    if (!toggles || typeof toggles !== "object") return;
    const prevHdr = useHdr;
    const prevWantMsaa = useMsaa && !useHdr && effectToggles.msaa;
    for (const k of Object.keys(effectToggles)) {
      if (toggles[k] !== undefined) effectToggles[k] = Boolean(toggles[k]);
    }
    const nextHdr = Boolean(effectToggles.hdrBuffer) && hdrSupported;
    const nextWantMsaa = useMsaa && !nextHdr && effectToggles.msaa;
    useHdr = nextHdr;
    if ((nextHdr !== prevHdr || nextWantMsaa !== prevWantMsaa) && targetWidth > 0 && targetHeight > 0) {
      resize(targetWidth, targetHeight, true);
    }
    syncToggleUniforms();
  };

  const syncParamUniforms = () => {
    if (destroyed || !gl || gl.isContextLost?.()) return;
    gl.useProgram(program);
    gl.uniform4f(
      uniforms.uLift,
      Number(effectParams.lift.x),
      Number(effectParams.lift.y),
      Number(effectParams.lift.z),
      Number(effectParams.lift.w),
    );
    gl.uniform4f(
      uniforms.uGamma,
      Number(effectParams.gamma.x),
      Number(effectParams.gamma.y),
      Number(effectParams.gamma.z),
      Number(effectParams.gamma.w),
    );
    gl.uniform4f(
      uniforms.uGain,
      Number(effectParams.gain.x),
      Number(effectParams.gain.y),
      Number(effectParams.gain.z),
      Number(effectParams.gain.w),
    );
    gl.uniform1f(uniforms.uContrast, Number(effectParams.contrast));
    gl.uniform1f(uniforms.uSaturation, Number(effectParams.saturation));
    gl.uniform1f(uniforms.uCAIntensity, Number(effectParams.caIntensity));
    gl.uniform1f(uniforms.uPaniniDistance, Number(effectParams.paniniDistance));
    gl.uniform1f(uniforms.uPaniniCrop, Number(effectParams.paniniCrop));
    gl.uniform1f(uniforms.uDOFRadius, Number(currentDofRadius ?? 0));
    gl.uniform1f(uniforms.uPostExposure, Number(currentPostExposure ?? 0));
    lastUploadedExposure = NaN;
    lastUploadedDof = NaN;
    lastUploadedFilterR = NaN;
    lastUploadedFilterG = NaN;
    lastUploadedFilterB = NaN;
    gl.useProgram(null);
  };

  const getEffectParams = () => JSON.parse(JSON.stringify(effectParams));

  const setEffectParams = (patch = {}) => {
    if (!patch || typeof patch !== "object") return getEffectParams();
    const setNum = (key) => {
      if (patch[key] !== undefined && Number.isFinite(Number(patch[key]))) {
        effectParams[key] = Number(patch[key]);
      }
    };
    setNum("postExposure");
    setNum("contrast");
    setNum("saturation");
    setNum("caIntensity");
    setNum("dofRadius");
    setNum("paniniDistance");
    setNum("paniniCrop");

    if (patch.colorFilter && typeof patch.colorFilter === "object") {
      for (const ch of ["r", "g", "b"]) {
        if (
          patch.colorFilter[ch] !== undefined &&
          Number.isFinite(Number(patch.colorFilter[ch]))
        ) {
          effectParams.colorFilter[ch] = Number(patch.colorFilter[ch]);
          targetColorFilter[ch] = effectParams.colorFilter[ch];
        }
      }
      if (introAnimFrame === null) currentColorFilterWeight = 1.0;
    }
    for (const vecKey of ["lift", "gamma", "gain"]) {
      if (patch[vecKey] && typeof patch[vecKey] === "object") {
        for (const ch of ["x", "y", "z", "w"]) {
          if (
            patch[vecKey][ch] !== undefined &&
            Number.isFinite(Number(patch[vecKey][ch]))
          ) {
            effectParams[vecKey][ch] = Number(patch[vecKey][ch]);
          }
        }
      }
    }
    if (patch.dofRadius !== undefined && introAnimFrame === null) {
      currentDofRadius = effectParams.dofRadius;
    }
    if (patch.postExposure !== undefined && introAnimFrame === null) {
      currentPostExposure = effectParams.postExposure;
    }
    syncParamUniforms();
    return getEffectParams();
  };

  const resetEffectParams = () => setEffectParams(initialEffectParamsSnapshot);

  const buildEffectJsonFiles = () => {
    const out = {};
    const setOverride = (obj, propKey, value) => {
      if (!obj) return;
      if (!obj[propKey] || typeof obj[propKey] !== "object") {
        obj[propKey] = { m_OverrideState: 1, m_Value: value };
      } else {
        obj[propKey].m_OverrideState = 1;
        obj[propKey].m_Value = value;
      }
    };
    if (byName["ChromaticAberration"]) {
      const c = JSON.parse(JSON.stringify(byName["ChromaticAberration"]));
      setOverride(c, "intensity", effectParams.caIntensity);
      out["effects/ChromaticAberration.json"] = c;
    }
    if (byName["ColorAdjustments"]) {
      const c = JSON.parse(JSON.stringify(byName["ColorAdjustments"]));
      setOverride(c, "postExposure", effectParams.postExposure);
      setOverride(c, "contrast", effectParams.contrast);
      setOverride(c, "saturation", effectParams.saturation);
      setOverride(c, "colorFilter", {
        r: effectParams.colorFilter.r,
        g: effectParams.colorFilter.g,
        b: effectParams.colorFilter.b,
        a: Number(c?.colorFilter?.m_Value?.a ?? 1),
      });
      out["effects/ColorAdjustments.json"] = c;
    }
    if (byName["DepthOfField"]) {
      const c = JSON.parse(JSON.stringify(byName["DepthOfField"]));
      setOverride(c, "gaussianMaxRadius", effectParams.dofRadius);
      out["effects/DepthOfField.json"] = c;
    }
    if (byName["LiftGammaGain"]) {
      const c = JSON.parse(JSON.stringify(byName["LiftGammaGain"]));
      setOverride(c, "lift", { ...effectParams.lift });
      setOverride(c, "gamma", { ...effectParams.gamma });
      setOverride(c, "gain", { ...effectParams.gain });
      out["effects/LiftGammaGain.json"] = c;
    }
    if (byName["PaniniProjection"]) {
      const c = JSON.parse(JSON.stringify(byName["PaniniProjection"]));
      setOverride(c, "distance", effectParams.paniniDistance);
      setOverride(c, "cropToFit", effectParams.paniniCrop);
      out["effects/PaniniProjection.json"] = c;
    }
    return out;
  };

  const stepIntro = (now) => {
    if (destroyed || introPaused) {
      introAnimFrame = null;
      return;
    }
    const t = Math.min(1, Math.max(0, (now - introStartTime) / introDurationMs));
    const easeOut = Math.pow(1 - t, 2.5);
    currentPostExposure = introPeakExposure * easeOut;
    currentDofRadius = introPeakBlur * easeOut;
    if (isIntroFlashVolume) currentColorFilterWeight = easeOut;
    if (t < 1) {
      introAnimFrame = requestAnimationFrame(stepIntro);
    } else {
      introAnimFrame = null;
      currentPostExposure = 0;
      currentDofRadius = 0;
      if (isIntroFlashVolume) currentColorFilterWeight = 0;
    }
  };

  const playStartIntro = (durationMs = 1400) => {
    cancelAnimationFrame(introAnimFrame);
    introAnimFrame = null;
    introStartTime = performance.now();
    introDurationMs = Math.max(1, durationMs);
    introPeakExposure = Math.min(initialExposure, 3.2);
    introPeakBlur = dofRadius * 4.0;
    if (isIntroFlashVolume) currentColorFilterWeight = 1.0;
    if (introPaused) {
      introPausedAt = introStartTime;
      currentPostExposure = introPeakExposure;
      currentDofRadius = introPeakBlur;
      return;
    }
    introPausedAt = 0;
    introAnimFrame = requestAnimationFrame(stepIntro);
  };

  const setPaused = (paused) => {
    const nextPaused = Boolean(paused);
    if (nextPaused === introPaused) return;
    introPaused = nextPaused;
    if (introPaused) {
      if (introAnimFrame !== null) {
        cancelAnimationFrame(introAnimFrame);
        introAnimFrame = null;
        introPausedAt = performance.now();
      }
    } else if (introPausedAt > 0 && !destroyed) {
      introStartTime += performance.now() - introPausedAt;
      introPausedAt = 0;
      introAnimFrame = requestAnimationFrame(stepIntro);
    }
  };

  const bindSceneTarget = () => {
    if (destroyed || !gl || gl.isContextLost?.()) return;
    gl.bindFramebuffer(gl.FRAMEBUFFER, msaaActive ? msaaFbo : fbo);
    gl.viewport(0, 0, targetWidth, targetHeight);
  };

  const renderToScreen = () => {
    if (destroyed || !gl || gl.isContextLost?.()) return;
    if (msaaActive) {
      gl.bindFramebuffer(gl.READ_FRAMEBUFFER, msaaFbo);
      gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, fbo);
      gl.blitFramebuffer(
        0,
        0,
        targetWidth,
        targetHeight,
        0,
        0,
        targetWidth,
        targetHeight,
        gl.COLOR_BUFFER_BIT,
        gl.NEAREST,
      );
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, targetWidth, targetHeight);
    gl.disable(gl.BLEND);
    if (posLoc < 0) return;

    gl.useProgram(program);
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.enableVertexAttribArray(posLoc);
    gl.vertexAttribPointer(posLoc, 2, gl.FLOAT, false, 8, 0);

    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, texture);
    const expVal = Number(currentPostExposure ?? 0);
    if (expVal !== lastUploadedExposure) {
      gl.uniform1f(uniforms.uPostExposure, expVal);
      lastUploadedExposure = expVal;
    }
    const dofVal = Number(currentDofRadius ?? 0);
    if (dofVal !== lastUploadedDof) {
      gl.uniform1f(uniforms.uDOFRadius, dofVal);
      lastUploadedDof = dofVal;
    }
    const fR = 1 + (targetColorFilter.r - 1) * currentColorFilterWeight;
    const fG = 1 + (targetColorFilter.g - 1) * currentColorFilterWeight;
    const fB = 1 + (targetColorFilter.b - 1) * currentColorFilterWeight;
    if (fR !== lastUploadedFilterR || fG !== lastUploadedFilterG || fB !== lastUploadedFilterB) {
      gl.uniform3f(uniforms.uColorFilter, fR, fG, fB);
      lastUploadedFilterR = fR;
      lastUploadedFilterG = fG;
      lastUploadedFilterB = fB;
    }

    gl.drawArrays(gl.TRIANGLES, 0, 6);

    gl.disableVertexAttribArray(posLoc);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.bindBuffer(gl.ARRAY_BUFFER, null);
    gl.useProgram(null);
  };

  const isBypassed = () =>
    !(ca && effectToggles.chromaticAberration) &&
    !(colorAdj && effectToggles.colorAdjustments) &&
    !(dof && effectToggles.depthOfField) &&
    !(lgg && effectToggles.liftGammaGain) &&
    !(panini && effectToggles.paniniProjection) &&
    introAnimFrame === null &&
    introPausedAt === 0;

  const destroy = () => {
    if (destroyed) return;
    destroyed = true;
    cancelAnimationFrame(introAnimFrame);
    introAnimFrame = null;
    introPausedAt = 0;
    disposeMsaa();
    if (gl && !gl.isContextLost?.()) {
      if (texture) gl.deleteTexture(texture);
      if (fbo) gl.deleteFramebuffer(fbo);
      if (vbo) gl.deleteBuffer(vbo);
      if (program) gl.deleteProgram(program);
    }
    texture = null;
    fbo = null;
    vbo = null;
    program = null;
    uniforms = null;
  };

  return {
    resize,
    bindSceneTarget,
    renderToScreen,
    playStartIntro,
    setEffectToggles,
    getEffectParams,
    setEffectParams,
    resetEffectParams,
    buildEffectJsonFiles,
    setPaused,
    isBypassed,
    isHdr: () => useHdr,
    getHdrLabel: () => (useHdr ? "HDR 16F" : "8-bit"),
    destroy,
    dispose: destroy,
  };
}
