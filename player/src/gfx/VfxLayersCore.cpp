#include "gfx/VfxLayersCore.h"

#include <nlohmann/json.hpp>
#include <stb_image.h>
#include <stb_image_write.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace ba {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr size_t kMaxQuads = 512;
constexpr size_t kMaxVerts = kMaxQuads * 6;
constexpr float kPi = 3.14159265358979323846f;
constexpr const char* kPhaseNames[3] = {"beforeZoom", "duringZoom", "afterZoom"};
constexpr const char* kLayerNames[2] = {"large", "small"};

// Mulberry32 matching BokehLayer.vue / GlitterLayer.vue createSeededRandom
struct Mulberry32 {
    uint32_t state;
    explicit Mulberry32(uint32_t seed) : state(seed) {}
    float next() {
        state += 0x6D2B79F5u;
        uint32_t r = (state ^ (state >> 15)) * (1u | state);
        r ^= r + (r ^ (r >> 7)) * (61u | r);
        return static_cast<float>(r ^ (r >> 14)) / 4294967296.0f;
    }
};

fs::path utf8ToPath(const std::string& s) {
    return fs::path(reinterpret_cast<const char8_t*>(s.c_str()));
}

bool loadJsonFile(const fs::path& path, json& out) {
    std::error_code ec;
    if (!fs::exists(path, ec)) return false;
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;
    try {
        out = json::parse(ifs);
        return true;
    } catch (...) {
        return false;
    }
}

bool tryReadFloat(const json& v, float& out) {
    if (v.is_number()) {
        const float f = v.get<float>();
        if (std::isfinite(f)) {
            out = f;
            return true;
        }
    } else if (v.is_string()) {
        const std::string s = v.get<std::string>();
        if (!s.empty()) {
            char* end = nullptr;
            const double d = std::strtod(s.c_str(), &end);
            if (end != s.c_str() && std::isfinite(d)) {
                out = static_cast<float>(d);
                return true;
            }
        }
    }
    return false;
}

float readFloat(const json& obj, const char* key, float fallback) {
    if (!obj.is_object() || !obj.contains(key)) return fallback;
    float v = fallback;
    tryReadFloat(obj[key], v);
    return v;
}

bool readBool(const json& obj, const char* key, bool fallback) {
    if (!obj.is_object() || !obj.contains(key)) return fallback;
    const auto& v = obj[key];
    if (v.is_boolean()) return v.get<bool>();
    return fallback;
}

std::string readString(const json& obj, const char* key, const std::string& fallback = {}) {
    if (!obj.is_object() || !obj.contains(key) || !obj[key].is_string()) return fallback;
    return obj[key].get<std::string>();
}

int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::array<float, 3> parseColorRgb(const json& raw, std::array<float, 3> fallback) {
    if (raw.is_array() && raw.size() >= 3) {
        float r = 0.0f, g = 0.0f, b = 0.0f;
        if (tryReadFloat(raw[0], r) && tryReadFloat(raw[1], g) && tryReadFloat(raw[2], b)) {
            const bool isNorm = (r <= 1.0f && g <= 1.0f && b <= 1.0f);
            if (isNorm) {
                return {std::clamp(r, 0.0f, 1.0f), std::clamp(g, 0.0f, 1.0f), std::clamp(b, 0.0f, 1.0f)};
            }
            return {std::clamp(r, 0.0f, 255.0f) / 255.0f,
                    std::clamp(g, 0.0f, 255.0f) / 255.0f,
                    std::clamp(b, 0.0f, 255.0f) / 255.0f};
        }
    } else if (raw.is_string()) {
        std::string hex = raw.get<std::string>();
        while (!hex.empty() && std::isspace(static_cast<unsigned char>(hex.front()))) hex.erase(hex.begin());
        while (!hex.empty() && std::isspace(static_cast<unsigned char>(hex.back()))) hex.pop_back();
        if (!hex.empty() && hex.front() == '#') hex.erase(hex.begin());
        if (hex.size() == 6) {
            const int r0 = hexNibble(hex[0]), r1 = hexNibble(hex[1]);
            const int g0 = hexNibble(hex[2]), g1 = hexNibble(hex[3]);
            const int b0 = hexNibble(hex[4]), b1 = hexNibble(hex[5]);
            if (r0 >= 0 && r1 >= 0 && g0 >= 0 && g1 >= 0 && b0 >= 0 && b1 >= 0) {
                return {static_cast<float>(r0 * 16 + r1) / 255.0f,
                        static_cast<float>(g0 * 16 + g1) / 255.0f,
                        static_cast<float>(b0 * 16 + b1) / 255.0f};
            }
        }
    }
    return fallback;
}

const json* resolveEffectEntry(const json& root, const std::string& sid, const std::string& resId) {
    if (!root.is_object()) return nullptr;
    if (!sid.empty() && root.contains(sid) && root[sid].is_object()) return &root[sid];
    if (!resId.empty() && root.contains(resId) && root[resId].is_object()) return &root[resId];
    if (root.contains("default") && root["default"].is_object()) return &root["default"];
    return &root;
}

float readScaleField(const json& container, const char* layerKey, const char* phaseKey, float fallback) {
    if (!container.is_object() || !container.contains(layerKey)) return fallback;
    const json& rawLayer = container[layerKey];
    float v = fallback;
    if (rawLayer.is_object()) {
        if (rawLayer.contains(phaseKey) && tryReadFloat(rawLayer[phaseKey], v)) return v;
        return fallback;
    }
    tryReadFloat(rawLayer, v);
    return v;
}

bool loadPngMemory(const fs::path& path, std::vector<uint8_t>& outRgba, int& outW, int& outH) {
    std::error_code ec;
    if (path.empty() || !fs::exists(path, ec) || !fs::is_regular_file(path, ec)) return false;
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) return false;
    const std::streamsize sz = ifs.tellg();
    if (sz <= 0) return false;
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    if (!ifs.read(reinterpret_cast<char*>(buf.data()), sz)) return false;

    int w = 0, h = 0, comp = 0;
    stbi_uc* pixels = stbi_load_from_memory(buf.data(), static_cast<int>(buf.size()), &w, &h, &comp, 4);
    if (!pixels || w <= 0 || h <= 0) {
        if (pixels) stbi_image_free(pixels);
        return false;
    }
    outRgba.assign(pixels, pixels + static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
    outW = w;
    outH = h;
    stbi_image_free(pixels);
    return true;
}

} // namespace

// ---------------------------------------------------------------------------
// MaskGrid (160x90, 1:1 bokehMask.js / GlitterLayer.vue)
// ---------------------------------------------------------------------------
void VfxLayersCore::MaskGrid::clear() {
    grid.fill(0);
    points.clear();
}

void VfxLayersCore::MaskGrid::extractFromRgba(const uint8_t* rgba, int srcW, int srcH) {
    clear();
    if (!rgba || srcW <= 0 || srcH <= 0) return;

    auto sampleBlackComposited = [&](int sx, int sy, int ch) -> float {
        const int cx = std::clamp(sx, 0, srcW - 1);
        const int cy = std::clamp(sy, 0, srcH - 1);
        const size_t idx = (static_cast<size_t>(cy) * static_cast<size_t>(srcW) + static_cast<size_t>(cx)) * 4u;
        const float a = static_cast<float>(rgba[idx + 3u]) / 255.0f;
        return static_cast<float>(rgba[idx + static_cast<size_t>(ch)]) * a;
    };

    for (int y = 0; y < kMaskH; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(kMaskH);
        const float fy = v * static_cast<float>(srcH) - 0.5f;
        const int y0 = static_cast<int>(std::floor(fy));
        const float ty = fy - static_cast<float>(y0);

        for (int x = 0; x < kMaskW; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(kMaskW);
            const float fx = u * static_cast<float>(srcW) - 0.5f;
            const int x0 = static_cast<int>(std::floor(fx));
            const float tx = fx - static_cast<float>(x0);

            float rgb[3];
            for (int c = 0; c < 3; ++c) {
                const float p00 = sampleBlackComposited(x0, y0, c);
                const float p10 = sampleBlackComposited(x0 + 1, y0, c);
                const float p01 = sampleBlackComposited(x0, y0 + 1, c);
                const float p11 = sampleBlackComposited(x0 + 1, y0 + 1, c);
                const float top = p00 + (p10 - p00) * tx;
                const float bot = p01 + (p11 - p01) * tx;
                rgb[c] = top + (bot - top) * ty;
            }

            const int r = static_cast<int>(std::lround(rgb[0]));
            const int g = static_cast<int>(std::lround(rgb[1]));
            const int b = static_cast<int>(std::lround(rgb[2]));
            const size_t pIdx = static_cast<size_t>(y) * kMaskW + static_cast<size_t>(x);
            if (r > 100 && r > g + 40 && r > b + 40) {
                grid[pIdx] = 1;
                points.push_back({u, v});
            }
        }
    }
}

void VfxLayersCore::MaskGrid::fillBokehDefaultCorners(int phaseIdx) {
    clear();
    const float corners4[4][2] = {{0.0f, 0.0f}, {static_cast<float>(kMaskW), 0.0f},
                                  {0.0f, static_cast<float>(kMaskH)},
                                  {static_cast<float>(kMaskW), static_cast<float>(kMaskH)}};
    const float corners2[2][2] = {{0.0f, 0.0f}, {static_cast<float>(kMaskW), static_cast<float>(kMaskH)}};
    const float r2 = 42.0f * 42.0f;

    for (int y = 0; y < kMaskH; ++y) {
        const float py = static_cast<float>(y) + 0.5f;
        for (int x = 0; x < kMaskW; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            bool inside = false;
            if (phaseIdx == 2) {
                for (const auto& c : corners2) {
                    const float dx = px - c[0], dy = py - c[1];
                    if (dx * dx + dy * dy <= r2) { inside = true; break; }
                }
            } else {
                for (const auto& c : corners4) {
                    const float dx = px - c[0], dy = py - c[1];
                    if (dx * dx + dy * dy <= r2) { inside = true; break; }
                }
            }
            if (inside) {
                grid[static_cast<size_t>(y) * kMaskW + static_cast<size_t>(x)] = 1;
                points.push_back({px / static_cast<float>(kMaskW), py / static_cast<float>(kMaskH)});
            }
        }
    }
}

void VfxLayersCore::MaskGrid::fillFull() {
    grid.fill(1);
    points.clear();
    points.reserve(kMaskW * kMaskH);
    for (int y = 0; y < kMaskH; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(kMaskH);
        for (int x = 0; x < kMaskW; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(kMaskW);
            points.push_back({u, v});
        }
    }
}

bool VfxLayersCore::MaskGrid::isAllowed(float normX, float normY) const {
    if (points.empty() || normX < 0.0f || normX > 1.0f || normY < 0.0f || normY > 1.0f) return false;
    const int gx = std::clamp(static_cast<int>(std::floor(normX * kMaskW)), 0, kMaskW - 1);
    const int gy = std::clamp(static_cast<int>(std::floor(normY * kMaskH)), 0, kMaskH - 1);
    return grid[static_cast<size_t>(gy) * kMaskW + static_cast<size_t>(gx)] == 1;
}

bool VfxLayersCore::MaskGrid::isCircleStrictlyInside(float cx, float cy, float rPx,
                                                      float screenW, float screenH) const {
    if (cx < 0.0f || cx > 1.0f || cy < 0.0f || cy > 1.0f || !isAllowed(cx, cy)) return false;
    const float normRx = rPx / std::max(1.0f, screenW);
    const float normRy = rPx / std::max(1.0f, screenH);
    for (int i = 0; i < 12; ++i) {
        const float a = (static_cast<float>(i) / 12.0f) * (2.0f * kPi);
        if (!isAllowed(cx + std::cos(a) * normRx, cy + std::sin(a) * normRy)) return false;
    }
    for (int i = 0; i < 6; ++i) {
        const float a = (static_cast<float>(i) / 6.0f) * (2.0f * kPi);
        if (!isAllowed(cx + std::cos(a) * normRx * 0.55f, cy + std::sin(a) * normRy * 0.55f)) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------
void VfxLayersCore::clearSimulationState() {
    for (int l = 0; l < static_cast<int>(kLayerCount); ++l) {
        for (int p = 0; p < static_cast<int>(kPhaseCount); ++p) {
            m_bokehPools[l][p].clear();
            m_manualPoints[l][p].clear();
        }
    }
    for (int p = 0; p < static_cast<int>(kPhaseCount); ++p) {
        m_glitterPools[p].clear();
        m_bokehMasks[p].clear();
        m_glitterMasks[p].clear();
    }
    m_bokehManualTotal = 0;
    m_lastBokehQuads = 0;
    m_lastGlitterQuads = 0;
}

void VfxLayersCore::resize(float vpW, float vpH) {
    if (vpW <= 0.0f || vpH <= 0.0f) return;
    const bool changed = (std::abs(vpW - m_vpW) > 0.5f || std::abs(vpH - m_vpH) > 0.5f);
    m_vpW = vpW;
    m_vpH = vpH;
    if (changed && m_bokehCfgEnabled) {
        rebuildAllBokehPools();
    }
}

float VfxLayersCore::refScale() const {
    return std::clamp(std::min(m_vpW / 1920.0f, m_vpH / 1080.0f), 0.5f, 2.0f);
}

// ---------------------------------------------------------------------------
// Mask candidate resolution (1:1 bokehMask.js / GlitterLayer.vue)
// ---------------------------------------------------------------------------
void VfxLayersCore::loadMaskForPhase(MaskGrid& out, bool isBokeh, const fs::path& charDir,
                                      const std::string& sid, const std::string& sourceUrl, int phaseIdx,
                                      std::unordered_map<std::string, fs::path>& dirCache) {
    const std::string defaultFile = std::string(isBokeh ? "bokeh_" : "glitter_") + kPhaseNames[phaseIdx] + ".png";
    std::string raw = sourceUrl;
    std::string stripped = raw;
    if (stripped.rfind("./", 0) == 0) stripped.erase(0, 2);
    std::string nestedDir;
    std::string fileName = defaultFile;

    if (stripped.rfind("masks/", 0) == 0) {
        const std::string rest = stripped.substr(6);
        const size_t slash = rest.find('/');
        if (slash != std::string::npos) {
            nestedDir = rest.substr(0, slash);
            fileName = rest.substr(slash + 1);
        } else if (!rest.empty()) {
            fileName = rest;
        }
    } else if (!raw.empty() && raw.find('/') == std::string::npos && raw.find('\\') == std::string::npos) {
        fileName = raw;
    }

    const std::string cacheKey = sid.empty() ? "default" : sid;
    std::vector<std::pair<fs::path, fs::path>> candidates;
    auto addCand = [&](const fs::path& dir, const fs::path& full) {
        for (const auto& c : candidates) {
            if (c.second == full) return;
        }
        candidates.emplace_back(dir, full);
    };

    const fs::path fnPath = utf8ToPath(fileName);
    if (!nestedDir.empty()) {
        const fs::path d = charDir / "masks" / utf8ToPath(nestedDir);
        addCand(d, d / fnPath);
        if (auto it = dirCache.find(cacheKey); it != dirCache.end()) addCand(it->second, it->second / fnPath);
        addCand(charDir / "masks", charDir / "masks" / fnPath);
        if (!sid.empty() && sid != "default") {
            const fs::path sd = charDir / "masks" / utf8ToPath(sid);
            addCand(sd, sd / fnPath);
        }
        addCand(charDir / "masks" / "default", charDir / "masks" / "default" / fnPath);
    } else {
        if (auto it = dirCache.find(cacheKey); it != dirCache.end()) addCand(it->second, it->second / fnPath);
        addCand(charDir / "masks", charDir / "masks" / fnPath);
        if (!sid.empty() && sid != "default") {
            const fs::path sd = charDir / "masks" / utf8ToPath(sid);
            addCand(sd, sd / fnPath);
        }
        addCand(charDir / "masks" / "default", charDir / "masks" / "default" / fnPath);
        if (!stripped.empty()) addCand({}, charDir / utf8ToPath(stripped));
    }

    for (const auto& [dir, full] : candidates) {
        std::vector<uint8_t> rgba;
        int w = 0, h = 0;
        if (loadPngMemory(full, rgba, w, h)) {
            out.extractFromRgba(rgba.data(), w, h);
            if (!dir.empty()) dirCache[cacheKey] = dir;
            return;
        }
    }

    if (isBokeh) out.fillBokehDefaultCorners(phaseIdx);
    else out.fillFull();
}

// ---------------------------------------------------------------------------
// Config loading (bokeh.json, glitter.json, info.json fallbacks)
// ---------------------------------------------------------------------------
void VfxLayersCore::loadForCharacter(const CharacterConfig& cfg, float vpW, float vpH) {
    if (vpW > 0.0f) m_vpW = vpW;
    if (vpH > 0.0f) m_vpH = vpH;
    m_l2dScale = cfg.defaultL2dScale;
    m_introCutSeedOffset = 0;
    m_elapsedTime = 0.0f;
    m_lastDt = 0.0f;
    m_bokehWeights = {1.0f, 0.0f, 0.0f};
    m_glitterWeights = {1.0f, 0.0f, 0.0f};

    loadBokehConfig(cfg);
    loadGlitterConfig(cfg);
    rebuildAllBokehPools();
    rebuildAllGlitterPools();
}

void VfxLayersCore::loadBokehConfig(const CharacterConfig& cfg) {
    m_bokehCfgEnabled = false;
    m_bokehSeed = 2026u;
    m_bokehZoomStart = 4.5f;
    m_bokehZoomEnd = 15.5f;
    m_bokehGlobalOpacity = 1.0f;
    m_bokehCrossLayerMinDist = 0.75f;
    m_maskCheckCenterOnly = true;
    m_bokehColor = {248.0f / 255.0f, 244.0f / 255.0f, 238.0f / 255.0f};
    m_bokehManualTotal = 0;
    for (int l = 0; l < 2; ++l) {
        for (int p = 0; p < 3; ++p) {
            m_manualPoints[l][p].clear();
            m_bokehPools[l][p].clear();
        }
    }

    // Defaults matching BOKEH_LAYER_CONFIG in BokehLayer.vue
    const int defCounts[2][3] = {{10, 12, 4}, {8, 8, 8}};
    const float defSpacing[2][3] = {{0.75f, 0.55f, 0.45f}, {0.85f, 0.65f, 0.55f}};
    const float defRand[2][3] = {{1.0f, 0.5f, 0.5f}, {1.0f, 1.0f, 0.8f}};
    const float defDur[2][3] = {{6.5f, 10.0f, 7.0f}, {5.0f, 4.5f, 5.5f}};
    const float defMinDepth[2] = {0.25f, 0.6f};
    const float defMaxDepth[2] = {0.55f, 0.95f};

    json bokehRoot, infoRoot;
    const bool hasBokehFile = loadJsonFile(cfg.rootDir / "bokeh.json", bokehRoot);
    const bool hasInfoFile = loadJsonFile(cfg.rootDir / "info.json", infoRoot);
    const json* ec = hasBokehFile ? resolveEffectEntry(bokehRoot, cfg.sid, cfg.resourceId) : nullptr;
    const json* ic = hasInfoFile ? resolveEffectEntry(infoRoot, cfg.sid, cfg.resourceId) : nullptr;
    const json emptyObj = json::object();
    const json& E = ec ? *ec : emptyObj;
    const json& I = ic ? *ic : emptyObj;

    m_bokehCfgEnabled = readBool(E, "enabled", readBool(I, "bokeh", true));
    m_bokehSeed = static_cast<uint32_t>(std::max(1.0f, readFloat(E, "seed", readFloat(I, "bokehSeed", 2026.0f))));
    m_bokehGlobalOpacity = readFloat(E, "opacity", readFloat(I, "bokehOpacity", 1.0f));
    const float globalRand = readFloat(E, "randomness", readFloat(I, "bokehRandomness", 1.0f));
    m_bokehCrossLayerMinDist = std::clamp(
        readFloat(E, "crossLayerMinDist", readFloat(I, "bokehCrossLayerMinDist", 0.75f)), 0.0f, 1.5f);

    const json& spawnCfg = E.contains("spawnConfig") ? E["spawnConfig"]
                           : I.contains("bokehSpawnConfig") ? I["bokehSpawnConfig"] : emptyObj;
    m_maskCheckCenterOnly = readBool(spawnCfg, "maskCheckCenterOnly", true);

    if (E.contains("color")) m_bokehColor = parseColorRgb(E["color"], m_bokehColor);
    else if (I.contains("bokehColor")) m_bokehColor = parseColorRgb(I["bokehColor"], m_bokehColor);

    const json& tl = (E.contains("timeline") && E["timeline"].is_object()) ? E["timeline"]
                     : (I.contains("bokehTimeline") && I["bokehTimeline"].is_object()) ? I["bokehTimeline"] : emptyObj;
    m_bokehZoomStart = std::max(0.0f, readFloat(tl, "zoomStart", 4.5f));
    m_bokehZoomEnd = std::max(m_bokehZoomStart, readFloat(tl, "zoomEnd", 15.5f));

    const float baseRingCenter = readFloat(E, "ringCenter", readFloat(I, "bokehRingCenter", 0.22f));
    const float baseRingFalloff = readFloat(E, "ringFalloff", readFloat(I, "bokehRingFalloff", 1.0f));

    const json& layersObj = (E.contains("layers") && E["layers"].is_object()) ? E["layers"]
                            : (I.contains("bokehLayers") && I["bokehLayers"].is_object()) ? I["bokehLayers"] : emptyObj;
    const json& sizeScaleObj = E.contains("sizeScale") ? E["sizeScale"]
                               : I.contains("bokehSizeScale") ? I["bokehSizeScale"] : emptyObj;
    const json& opScaleObj = E.contains("opacityScale") ? E["opacityScale"]
                             : I.contains("bokehOpacityScale") ? I["bokehOpacityScale"] : emptyObj;

    for (int l = 0; l < 2; ++l) {
        const json& cl = (layersObj.contains(kLayerNames[l]) && layersObj[kLayerNames[l]].is_object())
                             ? layersObj[kLayerNames[l]] : emptyObj;
        const bool layerEnabled = readBool(cl, "enabled", true);
        const float minDepth = std::clamp(readFloat(cl, "minDepth", defMinDepth[l]), 0.1f, 1.0f);
        const float maxDepth = std::clamp(readFloat(cl, "maxDepth", defMaxDepth[l]), 0.1f, 1.0f);
        const float lRingC = readFloat(cl, "ringCenter", baseRingCenter);
        const float lRingF = readFloat(cl, "ringFalloff", baseRingFalloff);
        const float lSpacing = readFloat(cl, "minSpacingRatio", -1.0f);
        const float lSoft = readFloat(cl, "edgeSoftness", -1.0f);
        const std::string lShape = readString(cl, "shape");

        for (int p = 0; p < 3; ++p) {
            const json& cp = (cl.contains(kPhaseNames[p]) && cl[kPhaseNames[p]].is_object())
                                 ? cl[kPhaseNames[p]] : emptyObj;
            BokehPhaseCfg& bc = m_bokehCfgs[l][p];
            bc.enabled = layerEnabled && readBool(cp, "enabled", true);
            const std::string shapeStr = readString(cp, "shape", !lShape.empty() ? lShape : "gradient");
            bc.isGradient = (shapeStr == "gradient");
            bc.ringCenter = std::clamp(readFloat(cp, "ringCenter", lRingC), 0.0f, 1.0f);
            bc.ringFalloff = std::clamp(readFloat(cp, "ringFalloff", lRingF), 0.2f, 6.0f);
            bc.minSpacingRatio = std::clamp(
                readFloat(cp, "minSpacingRatio", (lSpacing >= 0.0f) ? lSpacing : defSpacing[l][p]), 0.1f, 2.5f);
            bc.edgeSoftness = std::clamp(
                readFloat(cp, "edgeSoftness", (lSoft >= 0.0f) ? lSoft : 1.0f), 0.01f, 0.85f);
            bc.minDepth = minDepth;
            bc.maxDepth = maxDepth;
            bc.count = std::max(0, static_cast<int>(std::lround(readFloat(cp, "count", static_cast<float>(defCounts[l][p])))));
            bc.minRadius = readFloat(cp, "minRadius", 120.0f);
            bc.maxRadius = readFloat(cp, "maxRadius", 180.0f);
            bc.opacity = readFloat(cp, "opacity", 1.0f) * m_bokehGlobalOpacity;
            bc.randomness = std::clamp(readFloat(cp, "randomness", defRand[l][p]) * globalRand, 0.0f, 2.0f);
            bc.duration = std::max(1.5f, readFloat(cp, "duration", defDur[l][p]));
            bc.sizeScale = std::clamp(readScaleField(sizeScaleObj, kLayerNames[l], kPhaseNames[p], 1.0f), 0.25f, 3.0f);
            bc.opacityScale = std::clamp(readScaleField(opScaleObj, kLayerNames[l], kPhaseNames[p], 1.0f), 0.0f, 3.0f);
            m_bokehDefaultCfgs[l][p] = bc;
        }
    }

    // manualPositions
    const json* manualArr = nullptr;
    if (E.contains("manualPositions") && E["manualPositions"].is_array()) manualArr = &E["manualPositions"];
    else if (I.contains("bokehManualPositions") && I["bokehManualPositions"].is_array()) manualArr = &I["bokehManualPositions"];
    if (manualArr) {
        for (const auto& pt : *manualArr) {
            if (!pt.is_object()) continue;
            float x = 0.0f, y = 0.0f;
            if (!pt.contains("x") || !pt.contains("y") || !tryReadFloat(pt["x"], x) || !tryReadFloat(pt["y"], y)) continue;
            const std::string phStr = readString(pt, "phase", "duringZoom");
            int pIdx = 1;
            if (phStr == "beforeZoom") pIdx = 0;
            else if (phStr == "afterZoom") pIdx = 2;
            const int lIdx = (readString(pt, "layer", "large") == "small") ? 1 : 0;
            m_manualPoints[lIdx][pIdx].push_back({std::clamp(x, 0.0f, 1.0f), std::clamp(y, 0.0f, 1.0f)});
            ++m_bokehManualTotal;
        }
    }

    // masks
    const json& masksObj = (E.contains("masks") && E["masks"].is_object()) ? E["masks"]
                           : (I.contains("bokehMasks") && I["bokehMasks"].is_object()) ? I["bokehMasks"] : emptyObj;
    const std::string fallbackMask = readString(E, "mask", readString(I, "bokehMask"));
    std::unordered_map<std::string, fs::path> dirCache;
    for (int p = 0; p < 3; ++p) {
        const std::string srcUrl = readString(masksObj, kPhaseNames[p], fallbackMask);
        loadMaskForPhase(m_bokehMasks[p], true, cfg.rootDir, cfg.sid, srcUrl, p, dirCache);
    }
}

void VfxLayersCore::loadGlitterConfig(const CharacterConfig& cfg) {
    m_glitterCfgEnabled = false;
    m_glitterSeed = 4049u;
    m_glitterZoomStart = 4.5f;
    m_glitterZoomEnd = 15.5f;
    m_glitterColor = {1.0f, 248.0f / 255.0f, 232.0f / 255.0f};
    for (int p = 0; p < 3; ++p) m_glitterPools[p].clear();

    // Defaults matching GLITTER_CONFIG in GlitterLayer.vue
    const int defCount[3] = {42, 52, 46};
    const float defMinS[3] = {1.5f, 1.6f, 1.5f};
    const float defMaxS[3] = {4.2f, 4.8f, 4.5f};
    const float defOp[3] = {0.72f, 0.82f, 0.78f};
    const float defSpd[3] = {0.008f, 0.01f, 0.009f};
    const float defTw[3] = {2.2f, 2.6f, 2.4f};

    json glitterRoot, infoRoot;
    const bool hasGlitterFile = loadJsonFile(cfg.rootDir / "glitter.json", glitterRoot);
    const bool hasInfoFile = loadJsonFile(cfg.rootDir / "info.json", infoRoot);
    const json* ec = hasGlitterFile ? resolveEffectEntry(glitterRoot, cfg.sid, cfg.resourceId) : nullptr;
    const json* ic = hasInfoFile ? resolveEffectEntry(infoRoot, cfg.sid, cfg.resourceId) : nullptr;
    const json emptyObj = json::object();
    const json& E = ec ? *ec : emptyObj;
    const json& I = ic ? *ic : emptyObj;

    m_glitterCfgEnabled = readBool(E, "enabled", readBool(I, "glitter", true));
    m_glitterSeed = static_cast<uint32_t>(std::max(1.0f, readFloat(E, "seed", readFloat(I, "glitterSeed", 4049.0f))));
    if (E.contains("color")) m_glitterColor = parseColorRgb(E["color"], m_glitterColor);
    else if (I.contains("glitterColor")) m_glitterColor = parseColorRgb(I["glitterColor"], m_glitterColor);

    const json& tl = (E.contains("timeline") && E["timeline"].is_object()) ? E["timeline"]
                     : (I.contains("glitterTimeline") && I["glitterTimeline"].is_object()) ? I["glitterTimeline"]
                     : (I.contains("bokehTimeline") && I["bokehTimeline"].is_object()) ? I["bokehTimeline"] : emptyObj;
    m_glitterZoomStart = std::max(0.0f, readFloat(tl, "zoomStart", 4.5f));
    m_glitterZoomEnd = std::max(m_glitterZoomStart, readFloat(tl, "zoomEnd", 15.5f));

    const json& layersObj = (E.contains("layers") && E["layers"].is_object()) ? E["layers"]
                            : (I.contains("glitterLayers") && I["glitterLayers"].is_object()) ? I["glitterLayers"] : emptyObj;
    for (int p = 0; p < 3; ++p) {
        const json& cp = (layersObj.contains(kPhaseNames[p]) && layersObj[kPhaseNames[p]].is_object())
                             ? layersObj[kPhaseNames[p]] : emptyObj;
        GlitterPhaseCfg& gc = m_glitterCfgs[p];
        gc.enabled = m_glitterCfgEnabled && readBool(cp, "enabled", true);
        gc.count = std::clamp(static_cast<int>(std::lround(readFloat(cp, "count", static_cast<float>(defCount[p])))), 0, 180);
        gc.minSize = std::max(0.5f, readFloat(cp, "minSize", defMinS[p]));
        gc.maxSize = std::max(1.0f, readFloat(cp, "maxSize", defMaxS[p]));
        gc.opacity = std::max(0.0f, readFloat(cp, "opacity", defOp[p]));
        gc.speed = std::max(0.0f, readFloat(cp, "speed", defSpd[p]));
        gc.twinkleSpeed = std::max(0.2f, readFloat(cp, "twinkleSpeed", defTw[p]));
        m_glitterDefaultCfgs[p] = gc;
    }

    const json& masksObj = (E.contains("masks") && E["masks"].is_object()) ? E["masks"]
                           : (I.contains("glitterMasks") && I["glitterMasks"].is_object()) ? I["glitterMasks"] : emptyObj;
    const std::string fallbackMask = readString(E, "mask", readString(I, "glitterMask"));
    std::unordered_map<std::string, fs::path> dirCache;
    for (int p = 0; p < 3; ++p) {
        const std::string srcUrl = readString(masksObj, kPhaseNames[p], fallbackMask);
        loadMaskForPhase(m_glitterMasks[p], false, cfg.rootDir, cfg.sid, srcUrl, p, dirCache);
    }
}

// ---------------------------------------------------------------------------
// Bokeh simulation (1:1 BokehLayer.vue)
// ---------------------------------------------------------------------------
VfxLayersCore::ProjectedCircle VfxLayersCore::projectBokehCircle(
    float normX, float normY, float radius, float depth, int phaseIdx, float l2dScale) const {
    const float baseScale = 0.8f;
    const float userZoom = ((l2dScale > 0.0f) ? l2dScale : baseScale) / baseScale;
    const float phaseZoomBoost = (phaseIdx == 2) ? 0.25f : (phaseIdx == 1) ? 0.15f : 0.0f;
    const float zoomDelta = std::clamp(userZoom + phaseZoomBoost, 0.65f, 3.5f) - 1.0f;

    const float zoomScale = std::clamp(1.0f + zoomDelta * (1.1f - depth) * 0.85f, 0.85f, 2.6f);
    const float posSpread = 1.0f + zoomDelta * (1.05f - depth) * 0.25f;
    return {
        std::clamp(0.5f + (normX - 0.5f) * posSpread, 0.002f, 0.998f),
        std::clamp(0.5f + (normY - 0.5f) * posSpread, 0.002f, 0.998f),
        radius * zoomScale
    };
}

float VfxLayersCore::findBestFittingRadius(
    int phaseIdx, float normX, float normY, float targetR, float minAllowedR,
    float depth, float screenW, float screenH, float l2dScale) const {
    const MaskGrid& mask = m_bokehMasks[phaseIdx];
    if (m_maskCheckCenterOnly) {
        return mask.isAllowed(normX, normY) ? targetR : 0.0f;
    }

    const auto projFull = projectBokehCircle(normX, normY, targetR, depth, phaseIdx, l2dScale);
    if (mask.isCircleStrictlyInside(projFull.fx, projFull.fy, projFull.r, screenW, screenH)) {
        return targetR;
    }
    if (targetR <= minAllowedR + 0.5f) return 0.0f;

    const auto projMin = projectBokehCircle(normX, normY, minAllowedR, depth, phaseIdx, l2dScale);
    if (!mask.isCircleStrictlyInside(projMin.fx, projMin.fy, projMin.r, screenW, screenH)) {
        return 0.0f;
    }

    float lo = minAllowedR, hi = targetR;
    for (int step = 0; step < 5; ++step) {
        const float mid = (lo + hi) * 0.5f;
        const auto pm = projectBokehCircle(normX, normY, mid, depth, phaseIdx, l2dScale);
        if (mask.isCircleStrictlyInside(pm.fx, pm.fy, pm.r, screenW, screenH)) lo = mid;
        else hi = mid;
    }
    return lo;
}

void VfxLayersCore::randomizeSingleBokeh(BokehParticle& p, const BokehPhaseCfg& cfg,
                                          bool isInitial, int phaseIdx, int layerIdx) {
    p.alphaFactor = 1.0f;
    p.cycle += 1;
    const uint32_t phaseHash = (phaseIdx == 1) ? 31u : (phaseIdx == 2) ? 73u : 11u;
    const uint32_t layerHash = (layerIdx == 1) ? 53u : 17u;
    const uint32_t effSeed = static_cast<uint32_t>(
        static_cast<int64_t>(m_bokehSeed) + ((phaseIdx == 2) ? 0 : m_introCutSeedOffset));
    const uint32_t seedVal = effSeed + phaseHash * 1009u + layerHash * 433u +
                             static_cast<uint32_t>(p.slotIndex) * 271u +
                             static_cast<uint32_t>(p.cycle) * 7919u;
    Mulberry32 rng(seedVal);
    const float rand = cfg.randomness;

    const float midR = (cfg.minRadius + cfg.maxRadius) * 0.5f;
    const float halfSpan = (cfg.maxRadius - cfg.minRadius) * 0.5f;
    const float radiusVal = midR + (rng.next() * 2.0f - 1.0f) * halfSpan * std::min(rand, 1.5f);

    const float radiusScale = cfg.sizeScale * refScale();
    const float strictMinR = std::max(4.0f, cfg.minRadius) * radiusScale;
    const float strictMaxR = std::max(strictMinR, cfg.maxRadius * radiusScale);
    const float targetR = std::clamp(radiusVal * radiusScale, strictMinR, strictMaxR);
    p.targetRadius = targetR;

    p.depth = cfg.minDepth + rng.next() * std::max(0.01f, cfg.maxDepth - cfg.minDepth);
    const float driftSpeed = (0.002f + rng.next() * 0.0035f) * (1.15f - p.depth * 0.5f);
    const float driftAngle = rng.next() * 2.0f * kPi;
    p.vx = std::cos(driftAngle) * driftSpeed;
    p.vy = std::sin(driftAngle) * driftSpeed - 0.001f;

    const auto& phasePts = m_bokehMasks[phaseIdx].points;
    if (phasePts.empty()) {
        p.hidden = true;
        p.normX = -1.0f;
        p.normY = -1.0f;
        p.radius = targetR;
        p.duration = cfg.duration;
        p.life = 0.0f;
        return;
    }

    const float screenW = std::max(1.0f, m_vpW);
    const float screenH = std::max(1.0f, m_vpH);

    std::vector<std::array<float, 3>> neighbors;
    for (const auto& other : m_bokehPools[layerIdx][phaseIdx]) {
        if (&other != &p && !other.hidden && other.normX >= 0.0f) {
            neighbors.push_back({other.normX * screenW, other.normY * screenH, other.radius});
        }
    }

    const float crossDist = (layerIdx == 1) ? m_bokehCrossLayerMinDist : 0.0f;
    std::vector<std::array<float, 3>> largeObs;
    if (crossDist > 0.0f) {
        for (const auto& other : m_bokehPools[0][phaseIdx]) {
            if (!other.hidden && other.normX >= 0.0f) {
                largeObs.push_back({other.normX * screenW, other.normY * screenH, other.radius});
            }
        }
    }

    struct Candidate {
        float normX, normY, radius, minClearance, crossClearance, score;
        bool crossBlocked;
    };

    const size_t step = std::max<size_t>(1, phasePts.size() / 260u);
    const size_t startOffset = static_cast<size_t>(rng.next() * static_cast<float>(step));
    std::vector<Candidate> cands;

    for (size_t i = startOffset; i < phasePts.size(); i += step) {
        const auto& pt = phasePts[i];
        const float candX = std::clamp(pt[0] + ((rng.next() - 0.5f) / kMaskW) * 0.75f, 0.002f, 0.998f);
        const float candY = std::clamp(pt[1] + ((rng.next() - 0.5f) / kMaskH) * 0.75f, 0.002f, 0.998f);

        const float fittedR = findBestFittingRadius(phaseIdx, candX, candY, targetR, strictMinR,
                                                    p.depth, screenW, screenH, m_l2dScale);
        if (fittedR <= 0.0f) continue;

        const float cx = candX * screenW;
        const float cy = candY * screenH;
        float minClearance = 1e9f;
        for (const auto& nb : neighbors) {
            const float dist = std::hypot(cx - nb[0], cy - nb[1]);
            const float req = (fittedR + nb[2]) * cfg.minSpacingRatio;
            minClearance = std::min(minClearance, dist - req);
        }

        bool crossBlocked = false;
        float crossClearance = 1e9f;
        for (const auto& lo : largeObs) {
            const float dist = std::hypot(cx - lo[0], cy - lo[1]);
            const float req = (fittedR + lo[2]) * crossDist;
            crossClearance = std::min(crossClearance, dist - req);
            if (dist < req) crossBlocked = true;
        }

        const float score = (neighbors.empty() ? 1000.0f : minClearance) +
                            fittedR * 0.15f + (rng.next() - 0.5f) * 18.0f;
        cands.push_back({candX, candY, fittedR, minClearance, crossClearance, score, crossBlocked});
    }

    if (cands.empty()) {
        p.hidden = true;
        p.normX = -1.0f;
        p.normY = -1.0f;
        p.radius = targetR;
        p.duration = cfg.duration;
        p.life = isInitial ? (rng.next() * cfg.duration) : 0.0f;
        return;
    }

    std::vector<Candidate> pick;
    for (const auto& c : cands) if (!c.crossBlocked && c.minClearance >= 0.0f) pick.push_back(c);
    bool fellBackToCross = false;
    if (pick.empty()) {
        for (const auto& c : cands) if (!c.crossBlocked) pick.push_back(c);
    }
    if (pick.empty()) {
        fellBackToCross = true;
        for (const auto& c : cands) if (c.minClearance >= 0.0f) pick.push_back(c);
    }
    if (pick.empty()) pick = cands;

    if (fellBackToCross && !largeObs.empty()) {
        std::sort(pick.begin(), pick.end(), [](const Candidate& a, const Candidate& b) {
            if (a.crossClearance != b.crossClearance) return a.crossClearance > b.crossClearance;
            return a.score > b.score;
        });
    } else {
        std::sort(pick.begin(), pick.end(), [](const Candidate& a, const Candidate& b) {
            return a.score > b.score;
        });
    }

    const size_t topK = std::min<size_t>(4, pick.size());
    const Candidate& chosen = pick[std::min(topK - 1, static_cast<size_t>(rng.next() * static_cast<float>(topK)))];

    p.hidden = false;
    p.normX = chosen.normX;
    p.normY = chosen.normY;
    p.radius = chosen.radius;

    const float alphaJitter = 1.0f + (rng.next() * 2.0f - 1.0f) * 0.3f * std::min(rand, 1.5f);
    p.alphaFactor = std::clamp(alphaJitter, 0.3f, 1.45f);
    const float durJitter = 1.0f + (rng.next() * 2.0f - 1.0f) * 0.3f * std::min(rand, 1.5f);
    p.duration = std::max(1.5f, cfg.duration * std::clamp(durJitter, 0.5f, 1.65f));
    p.life = isInitial ? (rng.next() * p.duration) : 0.0f;
}

void VfxLayersCore::initManualBokeh(BokehParticle& p, const ManualPoint& pt, const BokehPhaseCfg& cfg,
                                     int idx, int usedManualCount, int phaseIdx, int layerIdx, bool preserveLife) {
    p.slotIndex = idx;
    p.cycle = (p.cycle > 0) ? p.cycle : 1;
    const uint32_t phaseHash = (phaseIdx == 1) ? 31u : (phaseIdx == 2) ? 73u : 11u;
    const uint32_t layerHash = (layerIdx == 1) ? 53u : 17u;
    const uint32_t effSeed = static_cast<uint32_t>(
        static_cast<int64_t>(m_bokehSeed) + ((phaseIdx == 2) ? 0 : m_introCutSeedOffset));
    const uint32_t seedVal = effSeed + phaseHash * 1009u + layerHash * 433u +
                             static_cast<uint32_t>(idx) * 271u +
                             static_cast<uint32_t>(p.cycle) * 7919u;
    Mulberry32 rng(seedVal);
    const float rand = cfg.randomness;

    const float midR = (cfg.minRadius + cfg.maxRadius) * 0.5f;
    const float halfSpan = (cfg.maxRadius - cfg.minRadius) * 0.5f;
    const float radiusVal = midR + (rng.next() * 2.0f - 1.0f) * halfSpan * std::min(rand, 1.5f);
    const float radiusScale = cfg.sizeScale * refScale();
    const float strictMinR = std::max(4.0f, cfg.minRadius) * radiusScale;
    const float strictMaxR = std::max(strictMinR, cfg.maxRadius * radiusScale);
    const float targetR = std::clamp(radiusVal * radiusScale, strictMinR, strictMaxR);

    p.isManual = true;
    p.hidden = false;
    p.normX = pt.x;
    p.normY = pt.y;
    p.depth = (cfg.minDepth + cfg.maxDepth) * 0.5f;
    p.targetRadius = targetR;
    p.radius = targetR;
    p.vx = 0.0f;
    p.vy = 0.0f;

    const float alphaJitter = 1.0f + (rng.next() * 2.0f - 1.0f) * 0.3f * std::min(rand, 1.5f);
    p.alphaFactor = std::clamp(alphaJitter, 0.3f, 1.45f);
    const float durJitter = 1.0f + (rng.next() * 2.0f - 1.0f) * 0.3f * std::min(rand, 1.5f);
    p.duration = std::max(1.5f, cfg.duration * std::clamp(durJitter, 0.5f, 1.65f));
    if (!preserveLife) {
        p.life = ((static_cast<float>(idx) + 0.5f) / static_cast<float>(std::max(1, usedManualCount))) * p.duration;
    }
}

void VfxLayersCore::syncBokehPool(int layerIdx, int phaseIdx) {
    auto& pool = m_bokehPools[layerIdx][phaseIdx];
    const auto& pts = m_manualPoints[layerIdx][phaseIdx];
    const auto& cfg = m_bokehCfgs[layerIdx][phaseIdx];
    const size_t targetCount = static_cast<size_t>(std::max(0, cfg.count));
    const size_t usedManual = std::min(targetCount, pts.size());

    while (pool.size() < targetCount) {
        const size_t idx = pool.size();
        BokehParticle p;
        p.slotIndex = static_cast<int>(idx);
        pool.push_back(p);
        if (idx < usedManual) {
            initManualBokeh(pool.back(), pts[idx], cfg, static_cast<int>(idx),
                            static_cast<int>(usedManual), phaseIdx, layerIdx, false);
        } else {
            randomizeSingleBokeh(pool.back(), cfg, true, phaseIdx, layerIdx);
        }
    }
    if (pool.size() > targetCount) pool.resize(targetCount);
}

void VfxLayersCore::rebuildAllBokehPools() {
    for (int p = 0; p < 3; ++p) {
        for (int l = 0; l < 2; ++l) m_bokehPools[l][p].clear();
        for (int l = 0; l < 2; ++l) syncBokehPool(l, p);
    }
}

// ---------------------------------------------------------------------------
// Glitter simulation (1:1 GlitterLayer.vue)
// ---------------------------------------------------------------------------
bool VfxLayersCore::sampleGlitterPoint(int phaseIdx, uint32_t seedVal, float& outX, float& outY) const {
    const auto& pts = m_glitterMasks[phaseIdx].points;
    if (pts.empty()) return false;
    Mulberry32 rng(seedVal);
    const size_t idx = std::min(pts.size() - 1, static_cast<size_t>(rng.next() * static_cast<float>(pts.size())));
    const float jitterX = ((rng.next() - 0.5f) / kMaskW) * 0.85f;
    const float jitterY = ((rng.next() - 0.5f) / kMaskH) * 0.85f;
    outX = std::clamp(pts[idx][0] + jitterX, 0.002f, 0.998f);
    outY = std::clamp(pts[idx][1] + jitterY, 0.002f, 0.998f);
    return true;
}

VfxLayersCore::GlitterParticle VfxLayersCore::createGlitterParticle(
    int slotIndex, int phaseIdx, const GlitterPhaseCfg& cfg, bool initial, int respawnSeq) const {
    const uint32_t phaseSalt = (phaseIdx == 1) ? 911u : (phaseIdx == 2) ? 1733u : 307u;
    const uint32_t effSeed = static_cast<uint32_t>(
        static_cast<int64_t>(m_glitterSeed) + ((phaseIdx == 2) ? 0 : m_introCutSeedOffset));
    const uint32_t seedVal = effSeed + phaseSalt + static_cast<uint32_t>(slotIndex) * 197u +
                             (initial ? 0u : static_cast<uint32_t>(respawnSeq + 1) * 7919u);
    Mulberry32 rng(seedVal);

    const float minS = std::min(cfg.minSize, cfg.maxSize);
    const float maxS = std::max(minS, cfg.maxSize);
    const float sizePx = minS + rng.next() * (maxS - minS);
    const float angle = rng.next() * 2.0f * kPi;
    const float drift = cfg.speed * (0.5f + rng.next() * 0.8f);

    float sx = -1.0f, sy = -1.0f;
    const bool ok = sampleGlitterPoint(phaseIdx, seedVal + 17u, sx, sy);

    GlitterParticle p;
    p.slotIndex = slotIndex;
    p.respawnSeq = respawnSeq;
    p.hidden = !ok;
    p.x = sx;
    p.y = sy;
    p.vx = std::cos(angle) * drift * 0.65f;
    p.vy = std::sin(angle) * drift * 0.5f - cfg.speed * 0.55f;
    p.size = sizePx;
    p.phaseOffset = rng.next() * 2.0f * kPi;
    p.twinkleFreq = cfg.twinkleSpeed * (0.7f + rng.next() * 0.7f);
    p.peakAlpha = 0.45f + rng.next() * 0.55f;
    return p;
}

void VfxLayersCore::syncGlitterPool(int phaseIdx) {
    auto& pool = m_glitterPools[phaseIdx];
    const auto& cfg = m_glitterCfgs[phaseIdx];
    const size_t target = static_cast<size_t>(std::max(0, cfg.count));
    while (pool.size() < target) {
        pool.push_back(createGlitterParticle(static_cast<int>(pool.size()), phaseIdx, cfg, true, 0));
    }
    if (pool.size() > target) pool.resize(target);
}

void VfxLayersCore::rebuildAllGlitterPools() {
    for (int p = 0; p < 3; ++p) {
        m_glitterPools[p].clear();
        syncGlitterPool(p);
    }
}

// ---------------------------------------------------------------------------
// Intro cuts & frame update
// ---------------------------------------------------------------------------
void VfxLayersCore::resetTimeline() {
    m_introCutSeedOffset = 0;
    m_elapsedTime = 0.0f;
    m_bokehWeights = {1.0f, 0.0f, 0.0f};
    m_glitterWeights = {1.0f, 0.0f, 0.0f};
    rebuildAllBokehPools();
    rebuildAllGlitterPools();
}

void VfxLayersCore::onIntroCut(int cutIndex, bool hasSeed, int cutSeed) {
    if (cutIndex <= 0) {
        m_introCutSeedOffset = 0;
    } else {
        m_introCutSeedOffset = hasSeed ? cutSeed : (cutIndex * 7919);
    }
    if (enableBokeh) rebuildAllBokehPools();
    if (enableGlitter) rebuildAllGlitterPools();
}

void VfxLayersCore::update(float dt, bool paused, float elapsedTime) {
    if (paused) {
        m_lastDt = 0.0f;
        return;
    }
    m_lastDt = std::clamp(dt, 0.0f, 0.05f);
    m_elapsedTime = std::max(0.0f, elapsedTime);
}

void VfxLayersCore::pushQuad(std::vector<VfxVertex>& verts, float cx, float cy, float radius,
                              float vpW, float vpH, float r, float g, float b, float a,
                              float softness, float gradient, float ringCenter, float ringFalloff) {
    if (verts.size() + 6 > kMaxVerts || vpW <= 0.0f || vpH <= 0.0f) return;
    const float x0 = ((cx - radius) / vpW) * 2.0f - 1.0f;
    const float x1 = ((cx + radius) / vpW) * 2.0f - 1.0f;
    const float y0 = 1.0f - ((cy - radius) / vpH) * 2.0f;
    const float y1 = 1.0f - ((cy + radius) / vpH) * 2.0f;

    verts.push_back({x0, y0, -1.0f, -1.0f, r, g, b, a, softness, gradient, ringCenter, ringFalloff});
    verts.push_back({x1, y0,  1.0f, -1.0f, r, g, b, a, softness, gradient, ringCenter, ringFalloff});
    verts.push_back({x0, y1, -1.0f,  1.0f, r, g, b, a, softness, gradient, ringCenter, ringFalloff});
    verts.push_back({x0, y1, -1.0f,  1.0f, r, g, b, a, softness, gradient, ringCenter, ringFalloff});
    verts.push_back({x1, y0,  1.0f, -1.0f, r, g, b, a, softness, gradient, ringCenter, ringFalloff});
    verts.push_back({x1, y1,  1.0f,  1.0f, r, g, b, a, softness, gradient, ringCenter, ringFalloff});
}

void VfxLayersCore::buildFrameQuads(float vpW, float vpH, float fadeOutAmount,
                                    const MaskLagOffset& maskLag, float l2dScale,
                                    std::vector<VfxVertex>& outBokehVerts,
                                    std::vector<VfxVertex>& outGlitterVerts) {
    m_lastBokehQuads = 0;
    m_lastGlitterQuads = 0;
    outBokehVerts.clear();
    outGlitterVerts.clear();
    if (vpW <= 0.0f || vpH <= 0.0f) return;

    m_vpW = vpW;
    m_vpH = vpH;
    m_l2dScale = l2dScale;

    const float fadeMul = std::clamp(1.0f - fadeOutAmount, 0.0f, 1.0f);
    if (fadeMul <= 0.002f) return;

    const float delta = m_lastDt;
    const float blendSpeed = std::min(1.0f, delta * 3.5f);
    const float camX = maskLag.x;
    const float camY = maskLag.y;
    const float camScale = maskLag.scale;
    const float vs = std::clamp(debugViewScale, 0.25f, 2.0f);
    const float rScale = refScale();

    // ---- Bokeh pass ----
    if (enableBokeh && m_bokehCfgEnabled && userBokehOpacity > 0.0f) {
        int activePhase = 0;
        if (bokehPhaseLock >= 0 && bokehPhaseLock < 3) {
            activePhase = bokehPhaseLock;
            for (int p = 0; p < 3; ++p) m_bokehWeights[p] = (p == activePhase) ? 1.0f : 0.0f;
        } else {
            if (m_elapsedTime >= m_bokehZoomEnd) activePhase = 2;
            else if (m_elapsedTime >= m_bokehZoomStart) activePhase = 1;
            for (int p = 0; p < 3; ++p) {
                const float target = (p == activePhase) ? 1.0f : 0.0f;
                m_bokehWeights[p] += (target - m_bokehWeights[p]) * blendSpeed;
            }
        }
        const float bDelta = bokehFreeze ? 0.0f : delta;

        outBokehVerts.clear();
        for (int l = 0; l < 2; ++l) {
            for (int p = 0; p < 3; ++p) {
                const auto& cfg = m_bokehCfgs[l][p];
                if (!cfg.enabled || cfg.opacity * userBokehOpacity <= 0.0f) continue;

                const float phaseWeight = m_bokehWeights[p];
                auto& pool = m_bokehPools[l][p];
                if (cfg.count <= 0 && pool.empty()) continue;

                if (phaseWeight <= 0.004f) {
                    for (auto& pt : pool) {
                        pt.life += bDelta;
                        if (pt.life >= pt.duration) {
                            if (pt.isManual) pt.life = std::fmod(pt.life, pt.duration);
                            else randomizeSingleBokeh(pt, cfg, false, p, l);
                        }
                    }
                    continue;
                }

                for (auto& pt : pool) {
                    pt.life += bDelta;
                    if (!pt.hidden && !pt.isManual && bDelta > 0.0f) {
                        const float nextX = pt.normX + pt.vx * bDelta;
                        const float nextY = pt.normY + pt.vy * bDelta;
                        const auto nextProj = projectBokehCircle(nextX, nextY, pt.radius, pt.depth, p, l2dScale);
                        const bool allowed = m_maskCheckCenterOnly
                                                 ? m_bokehMasks[p].isAllowed(nextX, nextY)
                                                 : m_bokehMasks[p].isCircleStrictlyInside(
                                                       nextProj.fx, nextProj.fy, nextProj.r, vpW, vpH);
                        if (allowed) {
                            pt.normX = nextX;
                            pt.normY = nextY;
                        } else {
                            pt.vx = -pt.vx;
                            pt.vy = -pt.vy;
                        }
                    }
                    if (pt.life >= pt.duration) {
                        if (pt.isManual) pt.life = std::fmod(pt.life, pt.duration);
                        else randomizeSingleBokeh(pt, cfg, false, p, l);
                    }
                    if (pt.hidden) continue;

                    const float progress = std::clamp(pt.life / std::max(0.01f, pt.duration), 0.0f, 1.0f);
                    const float fadeCurve = std::pow(std::max(0.0f, std::sin(kPi * progress)), 1.4f);
                    const float alpha = cfg.opacity * userBokehOpacity * pt.alphaFactor *
                                        fadeCurve * phaseWeight * fadeMul * cfg.opacityScale;
                    if (alpha <= 0.001f) continue;

                    const auto proj = projectBokehCircle(pt.normX, pt.normY, pt.radius, pt.depth, p, l2dScale);
                    const float wx = 0.5f + (proj.fx - 0.5f) * camScale + camX;
                    const float wy = 0.5f + (proj.fy - 0.5f) * camScale + camY;
                    const float rr = proj.r * camScale;
                    const float sx = (0.5f + (wx - 0.5f) * vs) * vpW;
                    const float sy = (0.5f + (wy - 0.5f) * vs) * vpH;
                    const float sr = rr * vs;

                    pushQuad(outBokehVerts, sx, sy, sr, vpW, vpH,
                             m_bokehColor[0], m_bokehColor[1], m_bokehColor[2], alpha,
                             cfg.edgeSoftness, cfg.isGradient ? 1.0f : 0.0f, cfg.ringCenter, cfg.ringFalloff);
                }
            }
        }
        m_lastBokehQuads = static_cast<uint32_t>(outBokehVerts.size() / 6u);
    }

    // ---- Glitter pass ----
    if (enableGlitter && m_glitterCfgEnabled && userGlitterOpacity > 0.0f) {
        int activePhase = 0;
        if (glitterPhaseLock >= 0 && glitterPhaseLock < 3) {
            activePhase = glitterPhaseLock;
            for (int p = 0; p < 3; ++p) m_glitterWeights[p] = (p == activePhase) ? 1.0f : 0.0f;
        } else {
            if (m_elapsedTime >= m_glitterZoomEnd) activePhase = 2;
            else if (m_elapsedTime >= m_glitterZoomStart) activePhase = 1;
            for (int p = 0; p < 3; ++p) {
                const float target = (p == activePhase) ? 1.0f : 0.0f;
                m_glitterWeights[p] += (target - m_glitterWeights[p]) * blendSpeed;
            }
        }
        const float gDelta = glitterFreeze ? 0.0f : delta;

        outGlitterVerts.clear();
        for (int p = 0; p < 3; ++p) {
            const auto& cfg = m_glitterCfgs[p];
            if (!cfg.enabled || cfg.count <= 0 || cfg.opacity * userGlitterOpacity <= 0.0f ||
                m_glitterMasks[p].points.empty()) {
                continue;
            }
            const float weight = m_glitterWeights[p];
            if (weight <= 0.004f) continue;

            const uint32_t effSeed = static_cast<uint32_t>(
                static_cast<int64_t>(m_glitterSeed) + ((p == 2) ? 0 : m_introCutSeedOffset));
            auto& pool = m_glitterPools[p];
            for (size_t i = 0; i < pool.size(); ++i) {
                auto& pt = pool[i];
                if (pt.hidden) {
                    const uint32_t sv = effSeed + static_cast<uint32_t>(i) * 131u +
                                        static_cast<uint32_t>(pt.respawnSeq) * 7919u;
                    if (!sampleGlitterPoint(p, sv, pt.x, pt.y)) continue;
                    pt.hidden = false;
                }
                if (gDelta > 0.0f) {
                    const float nextX = pt.x + pt.vx * gDelta;
                    const float nextY = pt.y + pt.vy * gDelta;
                    if (nextX >= -0.02f && nextX <= 1.02f && nextY >= -0.02f && nextY <= 1.02f &&
                        m_glitterMasks[p].isAllowed(nextX, nextY)) {
                        pt.x = nextX;
                        pt.y = nextY;
                    } else {
                        pt.respawnSeq += 1;
                        const uint32_t sv = effSeed + static_cast<uint32_t>(i) * 131u +
                                            static_cast<uint32_t>(pt.respawnSeq) * 7919u;
                        if (!sampleGlitterPoint(p, sv, pt.x, pt.y)) {
                            pt.hidden = true;
                            continue;
                        }
                    }
                    pt.phaseOffset += pt.twinkleFreq * gDelta;
                }

                const float wave = 0.5f + 0.5f * std::sin(pt.phaseOffset);
                const float twinkle = std::pow(wave, 2.2f);
                const float alpha = cfg.opacity * userGlitterOpacity * pt.peakAlpha * twinkle * weight * fadeMul;
                if (alpha <= 0.002f) continue;

                const float wx = 0.5f + (pt.x - 0.5f) * camScale + camX;
                const float wy = 0.5f + (pt.y - 0.5f) * camScale + camY;
                const float rr = pt.size * (0.65f + 0.45f * twinkle) * camScale * rScale;
                const float sx = (0.5f + (wx - 0.5f) * vs) * vpW;
                const float sy = (0.5f + (wy - 0.5f) * vs) * vpH;
                const float sr = rr * vs;

                pushQuad(outGlitterVerts, sx, sy, sr, vpW, vpH,
                         m_glitterColor[0], m_glitterColor[1], m_glitterColor[2], alpha,
                         0.0f, 0.0f, 0.0f, 1.0f);
            }
        }
        m_lastGlitterQuads = static_cast<uint32_t>(outGlitterVerts.size() / 6u);
    }
}

// ---------------------------------------------------------------------------
// DevTools mask editing, manual points & atomic PNG export
// ---------------------------------------------------------------------------
size_t VfxLayersCore::paintMaskCircle(bool isBokeh, int phaseIdx, float normX, float normY,
                                       float brushRadiusGrid, bool erase) {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    MaskGrid& m = isBokeh ? m_bokehMasks[phaseIdx] : m_glitterMasks[phaseIdx];
    const float gx = normX * static_cast<float>(kMaskW);
    const float gy = normY * static_cast<float>(kMaskH);
    const float r = std::max(1.0f, brushRadiusGrid);
    const float r2 = r * r;
    const int x0 = std::max(0, static_cast<int>(std::floor(gx - r)));
    const int x1 = std::min(kMaskW - 1, static_cast<int>(std::ceil(gx + r)));
    const int y0 = std::max(0, static_cast<int>(std::floor(gy - r)));
    const int y1 = std::min(kMaskH - 1, static_cast<int>(std::ceil(gy + r)));
    const uint8_t val = erase ? 0u : 1u;

    for (int y = y0; y <= y1; ++y) {
        const float dy = (static_cast<float>(y) + 0.5f) - gy;
        for (int x = x0; x <= x1; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) - gx;
            if (dx * dx + dy * dy <= r2) {
                m.grid[static_cast<size_t>(y) * kMaskW + static_cast<size_t>(x)] = val;
            }
        }
    }

    m.points.clear();
    for (int y = 0; y < kMaskH; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(kMaskH);
        for (int x = 0; x < kMaskW; ++x) {
            if (m.grid[static_cast<size_t>(y) * kMaskW + static_cast<size_t>(x)] != 0u) {
                const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(kMaskW);
                m.points.push_back({u, v});
            }
        }
    }
    return m.points.size();
}

void VfxLayersCore::copyMaskToAllPhases(bool isBokeh, int srcPhaseIdx) {
    srcPhaseIdx = std::clamp(srcPhaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    const MaskGrid& src = isBokeh ? m_bokehMasks[srcPhaseIdx] : m_glitterMasks[srcPhaseIdx];
    for (int p = 0; p < static_cast<int>(kPhaseCount); ++p) {
        if (p == srcPhaseIdx) continue;
        MaskGrid& dst = isBokeh ? m_bokehMasks[p] : m_glitterMasks[p];
        dst.grid = src.grid;
        dst.points = src.points;
    }
    if (isBokeh) rebuildAllBokehPools();
    else rebuildAllGlitterPools();
}

void VfxLayersCore::resetMaskToDefault(bool isBokeh, int phaseIdx) {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    if (isBokeh) {
        m_bokehMasks[phaseIdx].fillBokehDefaultCorners(phaseIdx);
        rebuildAllBokehPools();
    } else {
        m_glitterMasks[phaseIdx].fillFull();
        rebuildAllGlitterPools();
    }
}

void VfxLayersCore::clearMask(bool isBokeh, int phaseIdx) {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    if (isBokeh) {
        m_bokehMasks[phaseIdx].clear();
        rebuildAllBokehPools();
    } else {
        m_glitterMasks[phaseIdx].clear();
        rebuildAllGlitterPools();
    }
}

const std::array<uint8_t, VfxLayersCore::kMaskW * VfxLayersCore::kMaskH>&
VfxLayersCore::maskGrid(bool isBokeh, int phaseIdx) const {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    return isBokeh ? m_bokehMasks[phaseIdx].grid : m_glitterMasks[phaseIdx].grid;
}

bool VfxLayersCore::saveMaskPng(bool isBokeh, int phaseIdx, const fs::path& charDir, std::string& outErr) const {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    const auto& g = maskGrid(isBokeh, phaseIdx);
    std::vector<uint8_t> rgba(static_cast<size_t>(kMaskW) * kMaskH * 4u, 0u);
    for (size_t i = 0; i < g.size(); ++i) {
        rgba[i * 4u + 0u] = g[i] ? 255u : 0u;
        rgba[i * 4u + 1u] = 0u;
        rgba[i * 4u + 2u] = 0u;
        rgba[i * 4u + 3u] = 255u;
    }

    std::vector<uint8_t> pngBytes;
    pngBytes.reserve(8192);
    auto writeCb = [](void* context, void* data, int size) {
        if (!context || !data || size <= 0) return;
        auto* vec = static_cast<std::vector<uint8_t>*>(context);
        const auto* bytes = static_cast<const uint8_t*>(data);
        vec->insert(vec->end(), bytes, bytes + size);
    };
    if (!stbi_write_png_to_func(writeCb, &pngBytes, kMaskW, kMaskH, 4, rgba.data(), kMaskW * 4) ||
        pngBytes.empty()) {
        outErr = "PNG encode failed";
        return false;
    }

    std::error_code ec;
    const fs::path masksDir = charDir / "masks";
    fs::create_directories(masksDir, ec);
    const std::string fileName = std::string(isBokeh ? "bokeh_" : "glitter_") + kPhaseNames[phaseIdx] + ".png";
    const fs::path targetPath = masksDir / fileName;
    const fs::path tmpPath = targetPath.wstring() + L".tmp";
    {
        std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
        if (!ofs) {
            outErr = "Cannot open mask temp file";
            return false;
        }
        ofs.write(reinterpret_cast<const char*>(pngBytes.data()), static_cast<std::streamsize>(pngBytes.size()));
        if (!ofs.good()) {
            outErr = "Mask write failed";
            return false;
        }
    }
    fs::rename(tmpPath, targetPath, ec);
    if (ec) {
        std::error_code ec2;
        fs::copy_file(tmpPath, targetPath, fs::copy_options::overwrite_existing, ec2);
        fs::remove(tmpPath, ec2);
        if (ec2) {
            outErr = "Mask rename failed: " + ec2.message();
            return false;
        }
    }
    return true;
}

VfxLayersCore::BokehPhaseCfg& VfxLayersCore::bokehPhaseCfg(int layerIdx, int phaseIdx) {
    layerIdx = std::clamp(layerIdx, 0, static_cast<int>(kLayerCount) - 1);
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    return m_bokehCfgs[layerIdx][phaseIdx];
}

const VfxLayersCore::BokehPhaseCfg& VfxLayersCore::bokehPhaseCfg(int layerIdx, int phaseIdx) const {
    layerIdx = std::clamp(layerIdx, 0, static_cast<int>(kLayerCount) - 1);
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    return m_bokehCfgs[layerIdx][phaseIdx];
}

void VfxLayersCore::resetBokehSpacing(int layerIdx, int phaseIdx) {
    layerIdx = std::clamp(layerIdx, 0, static_cast<int>(kLayerCount) - 1);
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    m_bokehCfgs[layerIdx][phaseIdx].minSpacingRatio = m_bokehDefaultCfgs[layerIdx][phaseIdx].minSpacingRatio;
    rebuildAllBokehPools();
}

void VfxLayersCore::resetBokehPhaseScales(int phaseIdx) {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    for (int l = 0; l < static_cast<int>(kLayerCount); ++l) {
        m_bokehCfgs[l][phaseIdx].sizeScale = 1.0f;
        m_bokehCfgs[l][phaseIdx].opacityScale = 1.0f;
    }
    rebuildAllBokehPools();
}

void VfxLayersCore::setBokehCrossLayerMinDist(float v) {
    m_bokehCrossLayerMinDist = std::clamp(v, 0.0f, 1.5f);
    rebuildAllBokehPools();
}

void VfxLayersCore::setBokehSeed(uint32_t s) {
    m_bokehSeed = std::max(1u, s);
    rebuildAllBokehPools();
}

void VfxLayersCore::rebuildBokehPools() {
    rebuildAllBokehPools();
}

const std::vector<VfxLayersCore::ManualPoint>& VfxLayersCore::bokehManualPoints(int layerIdx, int phaseIdx) const {
    layerIdx = std::clamp(layerIdx, 0, static_cast<int>(kLayerCount) - 1);
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    return m_manualPoints[layerIdx][phaseIdx];
}

size_t VfxLayersCore::bokehManualCountForPhase(int phaseIdx) const {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    return m_manualPoints[0][phaseIdx].size() + m_manualPoints[1][phaseIdx].size();
}

void VfxLayersCore::screenToBokehManualNorm(int layerIdx, int phaseIdx, float screenX, float screenY,
                                             float vpW, float vpH, const MaskLagOffset& maskLag, float l2dScale,
                                             float& outNormX, float& outNormY) const {
    layerIdx = std::clamp(layerIdx, 0, static_cast<int>(kLayerCount) - 1);
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    const auto& cfg = m_bokehCfgs[layerIdx][phaseIdx];
    const float midDepth = (cfg.minDepth + cfg.maxDepth) * 0.5f;
    const float vs = std::clamp(debugViewScale, 0.25f, 2.0f);
    const float camScale = std::max(0.05f, maskLag.scale);
    const float screenNx = screenX / std::max(1.0f, vpW);
    const float screenNy = screenY / std::max(1.0f, vpH);
    const float worldNx = 0.5f + (screenNx - 0.5f) / vs;
    const float worldNy = 0.5f + (screenNy - 0.5f) / vs;
    const float fx = 0.5f + (worldNx - 0.5f - maskLag.x) / camScale;
    const float fy = 0.5f + (worldNy - 0.5f - maskLag.y) / camScale;
    const float userZoom = ((l2dScale > 0.0f) ? l2dScale : 0.8f) / 0.8f;
    const float phaseZoomBoost = (phaseIdx == 2) ? 0.25f : (phaseIdx == 1) ? 0.15f : 0.0f;
    const float zoomDelta = std::clamp(userZoom + phaseZoomBoost, 0.65f, 3.5f) - 1.0f;
    const float posSpread = 1.0f + zoomDelta * (1.05f - midDepth) * 0.25f;
    outNormX = std::clamp(0.5f + (fx - 0.5f) / posSpread, 0.002f, 0.998f);
    outNormY = std::clamp(0.5f + (fy - 0.5f) / posSpread, 0.002f, 0.998f);
}

void VfxLayersCore::addBokehManualPoint(int layerIdx, int phaseIdx, float normX, float normY) {
    layerIdx = std::clamp(layerIdx, 0, static_cast<int>(kLayerCount) - 1);
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    m_manualPoints[layerIdx][phaseIdx].push_back({std::clamp(normX, 0.002f, 0.998f), std::clamp(normY, 0.002f, 0.998f)});
    m_bokehManualTotal = 0;
    for (int l = 0; l < 2; ++l) {
        for (int p = 0; p < 3; ++p) m_bokehManualTotal += m_manualPoints[l][p].size();
    }
    rebuildAllBokehPools();
}

bool VfxLayersCore::deleteNearestBokehManualPoint(int layerIdx, int phaseIdx, float screenX, float screenY,
                                                   float vpW, float vpH, const MaskLagOffset& maskLag,
                                                   float l2dScale, float maxDistPx) {
    layerIdx = std::clamp(layerIdx, 0, static_cast<int>(kLayerCount) - 1);
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    auto& pts = m_manualPoints[layerIdx][phaseIdx];
    const auto& pool = m_bokehPools[layerIdx][phaseIdx];
    const auto& cfg = m_bokehCfgs[layerIdx][phaseIdx];
    const float midDepth = (cfg.minDepth + cfg.maxDepth) * 0.5f;
    const float vs = std::clamp(debugViewScale, 0.25f, 2.0f);

    int bestIdx = -1;
    float bestDist = maxDistPx;
    for (size_t i = 0; i < pts.size(); ++i) {
        const float depth = (i < pool.size()) ? pool[i].depth : midDepth;
        const auto proj = projectBokehCircle(pts[i].x, pts[i].y, 1.0f, depth, phaseIdx, l2dScale);
        const float wx = 0.5f + (proj.fx - 0.5f) * maskLag.scale + maskLag.x;
        const float wy = 0.5f + (proj.fy - 0.5f) * maskLag.scale + maskLag.y;
        const float px = (0.5f + (wx - 0.5f) * vs) * vpW;
        const float py = (0.5f + (wy - 0.5f) * vs) * vpH;
        const float dist = std::hypot(screenX - px, screenY - py);
        if (dist < bestDist) {
            bestDist = dist;
            bestIdx = static_cast<int>(i);
        }
    }
    if (bestIdx < 0) return false;
    pts.erase(pts.begin() + bestIdx);
    m_bokehManualTotal = 0;
    for (int l = 0; l < 2; ++l) {
        for (int p = 0; p < 3; ++p) m_bokehManualTotal += m_manualPoints[l][p].size();
    }
    rebuildAllBokehPools();
    return true;
}

void VfxLayersCore::clearBokehManualPoints(int phaseIdx) {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    for (int l = 0; l < 2; ++l) m_manualPoints[l][phaseIdx].clear();
    m_bokehManualTotal = 0;
    for (int l = 0; l < 2; ++l) {
        for (int p = 0; p < 3; ++p) m_bokehManualTotal += m_manualPoints[l][p].size();
    }
    rebuildAllBokehPools();
}

void VfxLayersCore::getBokehClearanceCircles(int phaseIdx, float vpW, float vpH, const MaskLagOffset& maskLag,
                                              float l2dScale, std::vector<DebugBokehCircle>& out) const {
    out.clear();
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    const float vs = std::clamp(debugViewScale, 0.25f, 2.0f);
    for (int l = 0; l < static_cast<int>(kLayerCount); ++l) {
        const auto& cfg = m_bokehCfgs[l][phaseIdx];
        if (!cfg.enabled) continue;
        const auto& pool = m_bokehPools[l][phaseIdx];
        for (const auto& pt : pool) {
            if (pt.hidden || pt.normX < 0.0f) continue;
            const auto proj = projectBokehCircle(pt.normX, pt.normY, pt.radius, pt.depth, phaseIdx, l2dScale);
            const float wx = 0.5f + (proj.fx - 0.5f) * maskLag.scale + maskLag.x;
            const float wy = 0.5f + (proj.fy - 0.5f) * maskLag.scale + maskLag.y;
            DebugBokehCircle c;
            c.layerIdx = l;
            c.slotIndex = pt.slotIndex;
            c.isManual = pt.isManual;
            c.screenX = (0.5f + (wx - 0.5f) * vs) * vpW;
            c.screenY = (0.5f + (wy - 0.5f) * vs) * vpH;
            c.radiusPx = proj.r * maskLag.scale * vs;
            c.spacingRatio = cfg.minSpacingRatio;
            out.push_back(c);
        }
    }
}

VfxLayersCore::GlitterPhaseCfg& VfxLayersCore::glitterPhaseCfg(int phaseIdx) {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    return m_glitterCfgs[phaseIdx];
}

const VfxLayersCore::GlitterPhaseCfg& VfxLayersCore::glitterPhaseCfg(int phaseIdx) const {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    return m_glitterCfgs[phaseIdx];
}

void VfxLayersCore::resetGlitterPhase(int phaseIdx) {
    phaseIdx = std::clamp(phaseIdx, 0, static_cast<int>(kPhaseCount) - 1);
    m_glitterCfgs[phaseIdx] = m_glitterDefaultCfgs[phaseIdx];
    m_glitterPools[phaseIdx].clear();
    syncGlitterPool(phaseIdx);
}

void VfxLayersCore::setGlitterSeed(uint32_t s) {
    m_glitterSeed = std::max(1u, s);
    rebuildAllGlitterPools();
}

void VfxLayersCore::rebuildGlitterPools() {
    rebuildAllGlitterPools();
}

} // namespace ba
