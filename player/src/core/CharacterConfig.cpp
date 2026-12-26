#include "core/CharacterConfig.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>
#include <nlohmann/json.hpp>

namespace ba {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string pathToUtf8(const fs::path& p) {
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

fs::path utf8ToPath(const std::string& s) {
    return fs::path(reinterpret_cast<const char8_t*>(s.c_str()));
}

fs::path findFirstByExtension(const fs::path& dir, const std::string& ext) {
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ext) {
            return entry.path();
        }
    }
    return {};
}

bool loadJsonFile(const fs::path& path, json& out) {
    std::error_code ec;
    if (!fs::exists(path, ec)) return false;
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return false;
    try {
        out = json::parse(ifs);
        return true;
    } catch (...) {
        return false;
    }
}

bool tryReadFloat(const json& j, float& out) {
    if (j.is_number()) {
        const float v = j.get<float>();
        if (std::isfinite(v)) {
            out = v;
            return true;
        }
    } else if (j.is_string()) {
        try {
            const float v = std::stof(j.get<std::string>());
            if (std::isfinite(v)) {
                out = v;
                return true;
            }
        } catch (...) {
        }
    }
    return false;
}

bool tryReadFloatKey(const json& obj, const char* key, float& out) {
    if (!obj.is_object() || !obj.contains(key)) return false;
    return tryReadFloat(obj[key], out);
}

int readIntKey(const json& obj, const char* key, int fallback) {
    if (!obj.is_object() || !obj.contains(key)) return fallback;
    const auto& v = obj[key];
    if (v.is_number_integer()) return v.get<int>();
    if (v.is_number_float()) return static_cast<int>(std::lround(v.get<double>()));
    return fallback;
}

bool readBoolKey(const json& obj, const char* key, bool fallback) {
    if (!obj.is_object() || !obj.contains(key)) return fallback;
    const auto& v = obj[key];
    if (v.is_boolean()) return v.get<bool>();
    return fallback;
}

std::string readStringKey(const json& obj, const char* key, const std::string& fallback = {}) {
    if (!obj.is_object() || !obj.contains(key)) return fallback;
    const auto& v = obj[key];
    if (v.is_string()) return v.get<std::string>();
    return fallback;
}

int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

void parseHexColor(const std::string& hex, std::array<float, 3>& out) {
    const std::string low = toLowerAscii(hex);
    if (low == "black") {
        out = {0.0f, 0.0f, 0.0f};
        return;
    }
    if (low == "white") {
        out = {1.0f, 1.0f, 1.0f};
        return;
    }
    const size_t start = (!hex.empty() && hex[0] == '#') ? 1 : 0;
    const size_t len = hex.size() - start;
    if (len == 3) {
        int v[3];
        for (int i = 0; i < 3; ++i) {
            v[i] = hexNibble(hex[start + i]);
            if (v[i] < 0) return;
        }
        out = {
            static_cast<float>(v[0] * 17) / 255.0f,
            static_cast<float>(v[1] * 17) / 255.0f,
            static_cast<float>(v[2] * 17) / 255.0f,
        };
    } else if (len >= 6) {
        int v[6];
        for (int i = 0; i < 6; ++i) {
            v[i] = hexNibble(hex[start + i]);
            if (v[i] < 0) return;
        }
        out = {
            static_cast<float>(v[0] * 16 + v[1]) / 255.0f,
            static_cast<float>(v[2] * 16 + v[3]) / 255.0f,
            static_cast<float>(v[4] * 16 + v[5]) / 255.0f,
        };
    }
}

void parseEffectsObject(const json& eff, std::vector<PlayEffectTrigger>& out, FadeEffect& legacyFadeOut) {
    if (!eff.is_object()) return;

    auto addEntries = [&](const char* key, PlayEffectType type) {
        if (!eff.contains(key)) return;
        const auto& raw = eff[key];
        auto parseOne = [&](const json& item) {
            if (!item.is_object()) return;
            PlayEffectTrigger t;
            t.type = type;
            tryReadFloatKey(item, "delay", t.delay);
            t.hasDuration = tryReadFloatKey(item, "duration", t.duration);
            const std::string colStr = readStringKey(item, "color");
            if (!colStr.empty()) parseHexColor(colStr, t.color);
            t.hasScale = tryReadFloatKey(item, "scale", t.scale);
            t.hasX = tryReadFloatKey(item, "x", t.x) || tryReadFloatKey(item, "offsetX", t.x);
            t.hasY = tryReadFloatKey(item, "y", t.y) || tryReadFloatKey(item, "offsetY", t.y);
            if (item.contains("target") && item["target"].is_array()) {
                for (const auto& tgt : item["target"]) {
                    if (tgt.is_string()) t.targets.push_back(tgt.get<std::string>());
                }
            } else if (item.contains("target") && item["target"].is_string()) {
                t.targets.push_back(item["target"].get<std::string>());
            }
            if (type == PlayEffectType::FadeOut && !legacyFadeOut.valid) {
                legacyFadeOut.valid = true;
                legacyFadeOut.delay = t.delay;
                legacyFadeOut.duration = t.hasDuration ? t.duration : 0.2f;
                legacyFadeOut.color = t.color;
            }
            out.push_back(std::move(t));
        };
        if (raw.is_array()) {
            for (const auto& el : raw) parseOne(el);
        } else if (raw.is_object()) {
            parseOne(raw);
        }
    };

    addEntries("fadeIn", PlayEffectType::FadeIn);
    addEntries("fadeOut", PlayEffectType::FadeOut);
    addEntries("zoomIn", PlayEffectType::ZoomIn);
    addEntries("zoomOut", PlayEffectType::ZoomOut);
    addEntries("objectShow", PlayEffectType::ObjectShow);
    addEntries("objectHide", PlayEffectType::ObjectHide);
}

std::vector<PlayEntry> parsePlayArray(const json& arr) {
    std::vector<PlayEntry> out;
    if (!arr.is_array()) return out;
    for (const auto& item : arr) {
        if (!item.is_object()) continue;
        const std::string name = readStringKey(item, "name");
        if (name.empty()) continue;

        PlayEntry e;
        e.name = name;
        e.scene = readStringKey(item, "scene");
        e.slot = item.contains("slot") ? readIntKey(item, "slot", 0) : readIntKey(item, "track", 0);
        e.loop = readBoolKey(item, "loop", false);
        e.hasMix = tryReadFloatKey(item, "mix", e.mix);
        e.hasDelay = tryReadFloatKey(item, "delay", e.delay);
        e.hasSpeed = tryReadFloatKey(item, "speed", e.speed) || tryReadFloatKey(item, "timeScale", e.speed);
        e.hasStart = tryReadFloatKey(item, "start", e.start);
        e.hasEnd = tryReadFloatKey(item, "end", e.end);
        e.hasDuration = tryReadFloatKey(item, "duration", e.duration);
        e.hasOutroMix = tryReadFloatKey(item, "outroMix", e.outroMix);
        e.deferOnInteraction = readBoolKey(item, "deferOnInteraction", false);
        e.nextStatus = readStringKey(item, "nextStatus");

        if (item.contains("repeatDelay")) {
            const auto& rd = item["repeatDelay"];
            if (rd.is_array() && rd.size() >= 2) {
                float a = 0.0f, b = 0.0f;
                tryReadFloat(rd[0], a);
                tryReadFloat(rd[1], b);
                e.hasRepeatDelay = true;
                e.repeatDelayMin = std::max(0.0f, std::min(a, b));
                e.repeatDelayMax = std::max(0.0f, std::max(a, b));
            } else {
                float v = 0.0f;
                if (tryReadFloat(rd, v)) {
                    e.hasRepeatDelay = true;
                    e.repeatDelayMin = std::max(0.0f, v);
                    e.repeatDelayMax = e.repeatDelayMin;
                }
            }
        }

        if (item.contains("extraLoop") && item["extraLoop"].is_array() && item["extraLoop"].size() >= 2) {
            float a = 0.0f, b = 0.0f;
            tryReadFloat(item["extraLoop"][0], a);
            tryReadFloat(item["extraLoop"][1], b);
            e.hasExtraLoop = true;
            e.extraLoopMin = std::max(0, static_cast<int>(std::floor(std::min(a, b))));
            e.extraLoopMax = std::max(e.extraLoopMin, static_cast<int>(std::floor(std::max(a, b))));
        }

        if (item.contains("audio") && item["audio"].is_object()) {
            const auto& au = item["audio"];
            e.audio.valid = true;
            e.audio.name = readStringKey(au, "name");
            e.audio.hasDelay = tryReadFloatKey(au, "delay", e.audio.delay);
        }

        if (item.contains("effect") && item["effect"].is_object()) {
            parseEffectsObject(item["effect"], e.effects, e.fadeOut);
        }

        out.push_back(std::move(e));
    }
    return out;
}

InteractionPlayRule parseInteractionObj(const json& obj) {
    InteractionPlayRule rule;
    if (!obj.is_object()) return rule;
    if (obj.contains("main")) rule.main = parsePlayArray(obj["main"]);
    if (obj.contains("after")) rule.after = parsePlayArray(obj["after"]);
    return rule;
}

IdleRRule parseIdleRObj(const json& obj) {
    IdleRRule rule;
    if (!obj.is_object()) return rule;
    rule.valid = true;
    rule.hasOutroMix = tryReadFloatKey(obj, "outroMix", rule.outroMix);
    if (obj.contains("delayMs") && obj["delayMs"].is_array() && obj["delayMs"].size() == 2) {
        float a = 0.0f, b = 0.0f;
        if (tryReadFloat(obj["delayMs"][0], a) && tryReadFloat(obj["delayMs"][1], b)) {
            rule.hasDelayMs = true;
            rule.delayMinMs = std::min(a, b);
            rule.delayMaxMs = std::max(a, b);
        }
    }
    if (obj.contains("main")) rule.main = parsePlayArray(obj["main"]);
    if (obj.contains("pool") && obj["pool"].is_array()) {
        for (const auto& pe : obj["pool"]) {
            if (!pe.is_object() || !pe.contains("main")) continue;
            IdleRPoolEntry entry;
            float w = 1.0f;
            if (tryReadFloatKey(pe, "weight", w) && w > 0.0f) entry.weight = w;
            entry.main = parsePlayArray(pe["main"]);
            if (!entry.main.empty()) rule.pool.push_back(std::move(entry));
        }
    }
    return rule;
}

const json* findRuleValue(const json& primary, const json& fallback, const char* key) {
    if (primary.is_object() && primary.contains(key) && !primary[key].is_null()) return &primary[key];
    if (fallback.is_object() && fallback.contains(key) && !fallback[key].is_null()) return &fallback[key];
    return nullptr;
}

MaskPhaseRule parseMaskPhase(const json& trackCfg, const char* phaseName, const MaskPhaseRule& defaults) {
    if (!trackCfg.is_object()) return defaults;
    if (trackCfg.contains(phaseName)) {
        const auto& raw = trackCfg[phaseName];
        if (raw.is_boolean()) {
            const bool en = raw.get<bool>();
            return {en, en, false, 1.0f};
        }
        if (raw.is_object()) {
            MaskPhaseRule r = defaults;
            r.pan = readBoolKey(raw, "pan", defaults.pan);
            r.zoom = readBoolKey(raw, "zoom", defaults.zoom);
            r.absoluteZoom = readBoolKey(raw, "absoluteZoom", defaults.absoluteZoom);
            float mult = defaults.zoomMultiplier;
            if (tryReadFloatKey(raw, "zoomMultiplier", mult)) r.zoomMultiplier = mult;
            return r;
        }
    }
    if (std::string(phaseName) == "duringZoom" && trackCfg.contains("disableDuringZoom") &&
        trackCfg["disableDuringZoom"].is_boolean()) {
        const bool en = !trackCfg["disableDuringZoom"].get<bool>();
        return {en, en, false, 1.0f};
    }
    return defaults;
}

HitboxBounds parseHitbox(const json& parent, const char* key) {
    HitboxBounds hb;
    if (!parent.is_object() || !parent.contains(key) || !parent[key].is_array()) return hb;
    const auto& arr = parent[key];
    if (arr.size() >= 2) {
        hb.valid = true;
        tryReadFloat(arr[0], hb.halfW);
        tryReadFloat(arr[1], hb.halfH);
        if (arr.size() > 2) tryReadFloat(arr[2], hb.offsetX);
        if (arr.size() > 3) tryReadFloat(arr[3], hb.offsetY);
        if (arr.size() > 4) tryReadFloat(arr[4], hb.angle);
    }
    return hb;
}

void parsePhysics(const json& parent, const char* key, PhysicsConfig& cfg) {
    if (!parent.is_object() || !parent.contains(key) || !parent[key].is_object()) return;
    const auto& obj = parent[key];
    if (obj.contains("mode") && obj["mode"].is_string()) {
        cfg.mode = obj["mode"].get<std::string>();
    }
    if (cfg.mode == "follow") {
        cfg.maxX = 650.0f;
        cfg.maxY = 420.0f;
        cfg.scaleX = 1400.0f;
        cfg.scaleY = 900.0f;
    }
    tryReadFloatKey(obj, "maxX", cfg.maxX);
    tryReadFloatKey(obj, "maxY", cfg.maxY);
    cfg.minX = -cfg.maxX;
    cfg.minY = -cfg.maxY;
    tryReadFloatKey(obj, "minX", cfg.minX);
    tryReadFloatKey(obj, "minY", cfg.minY);
    tryReadFloatKey(obj, "scaleX", cfg.scaleX);
    tryReadFloatKey(obj, "scaleY", cfg.scaleY);
    if (obj.contains("followBones") && obj["followBones"].is_array()) {
        cfg.followBones.clear();
        for (const auto& b : obj["followBones"]) {
            if (b.is_string()) cfg.followBones.push_back(b.get<std::string>());
        }
    }
}

void parseTimelineFromJson(const json& root, const std::string& sid, const std::string& resourceId,
                           float* outStart, float* outEnd) {
    if (!root.is_object()) return;
    const json* entry = nullptr;
    if (!sid.empty() && root.contains(sid) && root[sid].is_object()) {
        entry = &root[sid];
    } else if (!resourceId.empty() && root.contains(resourceId) && root[resourceId].is_object()) {
        entry = &root[resourceId];
    } else if (root.contains("default") && root["default"].is_object()) {
        entry = &root["default"];
    }
    if (!entry || !entry->contains("timeline") || !(*entry)["timeline"].is_object()) return;
    const json& tl = (*entry)["timeline"];
    if (outStart) tryReadFloatKey(tl, "zoomStart", *outStart);
    if (outEnd) tryReadFloatKey(tl, "zoomEnd", *outEnd);
}

float readOverrideFloat(const json& obj, const char* key, float fallback) {
    if (!obj.is_object() || !obj.contains(key) || !obj[key].is_object()) return fallback;
    const auto& p = obj[key];
    if (readIntKey(p, "m_OverrideState", 0) == 0) return fallback;
    float v = fallback;
    tryReadFloatKey(p, "m_Value", v);
    return v;
}

std::array<float, 4> readOverrideVec4(const json& obj, const char* key, std::array<float, 4> fallback) {
    if (!obj.is_object() || !obj.contains(key) || !obj[key].is_object()) return fallback;
    const auto& p = obj[key];
    if (readIntKey(p, "m_OverrideState", 0) == 0 || !p.contains("m_Value") || !p["m_Value"].is_object()) {
        return fallback;
    }
    const auto& v = p["m_Value"];
    std::array<float, 4> out = fallback;
    tryReadFloatKey(v, "x", out[0]);
    tryReadFloatKey(v, "y", out[1]);
    tryReadFloatKey(v, "z", out[2]);
    tryReadFloatKey(v, "w", out[3]);
    return out;
}

void loadPostProcessFiles(const fs::path& folderPath, const std::vector<std::string>& relFiles, PostProcessParams& pp) {
    std::error_code ec;
    for (const auto& rel : relFiles) {
        fs::path cleanRel = utf8ToPath(rel);
        fs::path fullPath = folderPath / cleanRel;
        if (!fs::exists(fullPath, ec)) {
            fullPath = folderPath / "effects" / cleanRel.filename();
        }
        json cfg;
        if (!loadJsonFile(fullPath, cfg) || !cfg.is_object()) continue;
        if (readIntKey(cfg, "m_Enabled", 1) == 0 || readIntKey(cfg, "active", 1) == 0) continue;

        const std::string name = readStringKey(cfg, "m_Name");
        if (name == "ColorAdjustments") {
            const float rawExp = readOverrideFloat(cfg, "postExposure", 0.0f);
            pp.initialExposure = rawExp;
            pp.isIntroFlashVolume = (rawExp >= 1.0f);
            pp.postExposure = 0.0f;
            pp.contrast = readOverrideFloat(cfg, "contrast", 0.0f);
            pp.saturation = readOverrideFloat(cfg, "saturation", 0.0f);
            if (cfg.contains("colorFilter") && cfg["colorFilter"].is_object() &&
                readIntKey(cfg["colorFilter"], "m_OverrideState", 0) != 0 &&
                cfg["colorFilter"].contains("m_Value") && cfg["colorFilter"]["m_Value"].is_object()) {
                const auto& cf = cfg["colorFilter"]["m_Value"];
                tryReadFloatKey(cf, "r", pp.colorFilter[0]);
                tryReadFloatKey(cf, "g", pp.colorFilter[1]);
                tryReadFloatKey(cf, "b", pp.colorFilter[2]);
            }
            pp.useColorAdj = true;
            pp.hasAnyEffect = true;
        } else if (name == "LiftGammaGain") {
            pp.lift = readOverrideVec4(cfg, "lift", pp.lift);
            pp.gamma = readOverrideVec4(cfg, "gamma", pp.gamma);
            pp.gain = readOverrideVec4(cfg, "gain", pp.gain);
            pp.useLGG = true;
            pp.hasAnyEffect = true;
        } else if (name == "ChromaticAberration") {
            pp.caIntensity = readOverrideFloat(cfg, "intensity", 0.0f);
            pp.useCA = true;
            pp.hasAnyEffect = true;
        } else if (name == "DepthOfField") {
            pp.baseDofRadius = readOverrideFloat(cfg, "gaussianMaxRadius", 0.0f);
            pp.dofRadius = 0.0f;
            pp.useDOF = true;
            pp.hasAnyEffect = true;
        } else if (name == "PaniniProjection") {
            pp.paniniDistance = readOverrideFloat(cfg, "distance", 0.0f);
            pp.paniniCrop = readOverrideFloat(cfg, "cropToFit", 0.0f);
            pp.usePanini = true;
            pp.hasAnyEffect = true;
        }
    }
}

void parseProjectDefaults(const fs::path& folderPath, CharacterConfig& cfg) {
    json root;
    if (!loadJsonFile(folderPath / "project.json", root) || !root.is_object()) return;
    if (root.contains("title") && root["title"].is_string()) {
        std::string title = root["title"].get<std::string>();
        auto trimStr = [](std::string& s) {
            while (!s.empty() && static_cast<unsigned char>(s.front()) <= ' ') s.erase(s.begin());
            while (!s.empty() && static_cast<unsigned char>(s.back()) <= ' ') s.pop_back();
        };
        trimStr(title);
        std::string lower = title;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (const char* suffix : {" - memorial lobby", " (memorial lobby)", " memorial lobby"}) {
            const std::string suf(suffix);
            if (lower.size() > suf.size() && lower.compare(lower.size() - suf.size(), suf.size(), suf) == 0) {
                title.resize(title.size() - suf.size());
                trimStr(title);
                break;
            }
        }
        if (!title.empty()) cfg.displayName = title;
    }
    if (!root.contains("general") || !root["general"].is_object()) return;
    const auto& gen = root["general"];
    if (!gen.contains("properties") || !gen["properties"].is_object()) return;
    const auto& props = gen["properties"];

    auto readPropFloat = [&](const char* key, float& out) {
        if (!props.contains(key) || !props[key].is_object()) return;
        const auto& p = props[key];
        if (p.contains("value")) tryReadFloat(p["value"], out);
    };
    auto readPropBool = [&](const char* key, bool& out) {
        if (!props.contains(key) || !props[key].is_object()) return;
        const auto& p = props[key];
        if (p.contains("value") && p["value"].is_boolean()) out = p["value"].get<bool>();
    };
    auto readPropString = [&](const char* key, std::string& out) -> bool {
        if (!props.contains(key) || !props[key].is_object()) return false;
        const auto& p = props[key];
        if (p.contains("value") && p["value"].is_string()) {
            out = p["value"].get<std::string>();
            return true;
        }
        return false;
    };

    readPropFloat("l2d_scale", cfg.defaultL2dScale);
    readPropFloat("l2d_offset_x", cfg.defaultL2dOffsetX);
    readPropFloat("l2d_offset_y", cfg.defaultL2dOffsetY);
    readPropBool("enable_parallax", cfg.defaultEnableParallax);
    readPropFloat("parallax_strength", cfg.defaultParallaxStrength);

    float bgmPct = cfg.defaultBgmVolume * 100.0f;
    float voicePct = cfg.defaultVoiceVolume * 100.0f;
    readPropFloat("bgm_volume", bgmPct);
    readPropFloat("voice_volume", voicePct);
    cfg.defaultBgmVolume = std::clamp(bgmPct * 0.01f, 0.0f, 1.0f);
    cfg.defaultVoiceVolume = std::clamp(voicePct * 0.01f, 0.0f, 1.0f);

    readPropBool("eco_mode", cfg.defaultEcoMode);
    cfg.postProcess.ecoMode = cfg.defaultEcoMode;
    readPropBool("ba_click_fx", cfg.defaultClickFx);
    readPropBool("ba_click_fx_click", cfg.defaultClickFxClick);
    readPropBool("ba_click_fx_trail", cfg.defaultClickFxTrail);
    readPropBool("bokeh_show", cfg.defaultBokehShow);
    readPropFloat("bokeh_opacity", cfg.defaultBokehOpacity);
    readPropBool("glitter_show", cfg.defaultGlitterShow);
    readPropFloat("glitter_opacity", cfg.defaultGlitterOpacity);
    readPropBool("pp_chromatic_aberration", cfg.postProcess.toggleCA);
    readPropBool("pp_color_adjustments", cfg.postProcess.toggleColorAdj);
    readPropBool("pp_depth_of_field", cfg.postProcess.toggleDOF);
    readPropBool("pp_lift_gamma_gain", cfg.postProcess.toggleLGG);
    readPropBool("pp_panini_projection", cfg.postProcess.togglePanini);

    readPropBool("subtitle_show", cfg.defaultSubtitleStyle.show);
    readPropFloat("subtitle_size", cfg.defaultSubtitleStyle.size);
    readPropFloat("subtitle_pos_x", cfg.defaultSubtitleStyle.posX);
    readPropFloat("subtitle_pos_y", cfg.defaultSubtitleStyle.posY);
    std::string subColorStr;
    if (readPropString("subtitle_color", subColorStr)) {
        float r = 0.0f, g = 0.0f, b = 0.0f;
        std::istringstream iss(subColorStr);
        if (iss >> r >> g >> b) {
            cfg.defaultSubtitleStyle.color = {std::clamp(r, 0.0f, 1.0f),
                                              std::clamp(g, 0.0f, 1.0f),
                                              std::clamp(b, 0.0f, 1.0f)};
        }
    }
}

} // namespace

CharacterConfig loadCharacterConfig(const fs::path& folderPath) {
    CharacterConfig cfg;
    cfg.rootDir = folderPath;

    std::error_code ec;
    if (!fs::exists(folderPath, ec) || !fs::is_directory(folderPath, ec)) {
        cfg.errorMessage = "Character directory does not exist: " + pathToUtf8(folderPath);
        return cfg;
    }

    std::vector<std::string> ppFiles;
    bool hasInfoSubPosX = false;
    bool hasInfoSubPosY = false;
    float infoSubPosX = 0.0f;
    float infoSubPosY = 0.0f;

    // 1. Parse info.json
    const fs::path infoPath = folderPath / "info.json";
    if (fs::exists(infoPath, ec)) {
        std::ifstream ifs(infoPath, std::ios::binary);
        try {
            json root = json::parse(ifs);
            const json& def = (root.is_object() && root.contains("default") && root["default"].is_object())
                                  ? root["default"]
                                  : root;
            cfg.sid = readStringKey(def, "sid");
            cfg.resourceId = readStringKey(def, "resourceId", cfg.sid);
            cfg.bgmFile = readStringKey(def, "bgm");
            cfg.voiceRedirect = readStringKey(def, "voice");
            if (def.contains("redirect") && def["redirect"].is_object()) {
                const auto& red = def["redirect"];
                if (red.contains("audioPath") && red["audioPath"].is_object()) {
                    for (auto it = red["audioPath"].begin(); it != red["audioPath"].end(); ++it) {
                        if (it.value().is_string()) {
                            cfg.audioPathRedirect[it.key()] = it.value().get<std::string>();
                        }
                    }
                }
                if (red.contains("audioName") && red["audioName"].is_object()) {
                    for (auto it = red["audioName"].begin(); it != red["audioName"].end(); ++it) {
                        if (it.value().is_string()) {
                            cfg.audioNameRedirect[it.key()] = it.value().get<std::string>();
                        }
                    }
                }
            }
            tryReadFloatKey(def, "scale", cfg.scale);
            cfg.zIndex = readIntKey(def, "zIndex", 0);
            cfg.cameraBone = readStringKey(def, "cameraBone");
            cfg.panBone = readStringKey(def, "panBone");

            // Bones (string or { hitbox, control } object) + legacy redirect.bone fallback
            auto registerBone = [&](const std::string& actionKey, const json& raw) {
                BoneBinding bb;
                if (raw.is_string()) {
                    bb.hitbox = raw.get<std::string>();
                    bb.control = bb.hitbox;
                } else if (raw.is_object()) {
                    bb.hitbox = readStringKey(raw, "hitbox");
                    bb.control = readStringKey(raw, "control", bb.hitbox);
                }
                if (!bb.hitbox.empty()) {
                    cfg.boneBindings[actionKey] = bb;
                }
            };

            if (def.contains("bones") && def["bones"].is_object()) {
                const auto& b = def["bones"];
                for (auto it = b.begin(); it != b.end(); ++it) {
                    if (it.key() == "camera" && cfg.cameraBone.empty() && it.value().is_string()) {
                        cfg.cameraBone = it.value().get<std::string>();
                    } else if (it.key() == "pan" && cfg.panBone.empty() && it.value().is_string()) {
                        cfg.panBone = it.value().get<std::string>();
                    } else {
                        registerBone(it.key(), it.value());
                    }
                }
            } else {
                auto resolveLegacyBone = [&](const char* stdKey, const char* fallbackName) -> std::string {
                    if (def.contains("redirect") && def["redirect"].is_object() &&
                        def["redirect"].contains("bone") && def["redirect"]["bone"].is_object()) {
                        const auto& bm = def["redirect"]["bone"];
                        for (auto it = bm.begin(); it != bm.end(); ++it) {
                            if (it.value().is_string() && toLowerAscii(it.value().get<std::string>()) == stdKey) {
                                return it.key();
                            }
                        }
                    }
                    return fallbackName;
                };
                cfg.boneBindings["pat1"] = {resolveLegacyBone("touch_point_key", "Touch_Point_Key"),
                                            resolveLegacyBone("touch_point_key", "Touch_Point_Key")};
                cfg.boneBindings["look"] = {resolveLegacyBone("touch_eye_key", "Touch_Eye_Key"),
                                            resolveLegacyBone("touch_eye_key", "Touch_Eye_Key")};
                cfg.boneBindings["talk"] = {resolveLegacyBone("hip", "Hip"), resolveLegacyBone("hip", "Hip")};
                cfg.boneBindings["cheek"] = {resolveLegacyBone("right_chin", "Right_Chin"),
                                             resolveLegacyBone("right_chin", "Right_Chin")};
            }

            // Action priority order matching CharacterObject.js (plus talk2)
            const char* kPriority[] = {"pat1", "pat2", "cheek", "talk", "talk2", "look"};
            for (const char* k : kPriority) {
                if (cfg.boneBindings.contains(k)) cfg.boneOrder.emplace_back(k);
            }
            for (const auto& [k, _] : cfg.boneBindings) {
                if (k == "camera" || k == "pan") continue;
                if (std::find(cfg.boneOrder.begin(), cfg.boneOrder.end(), k) == cfg.boneOrder.end()) {
                    cfg.boneOrder.push_back(k);
                }
            }

            // Populate legacy string fields
            if (auto it = cfg.boneBindings.find("pat1"); it != cfg.boneBindings.end()) cfg.pat1Bone = it->second.hitbox;
            else if (auto it2 = cfg.boneBindings.find("pat"); it2 != cfg.boneBindings.end()) cfg.pat1Bone = it2->second.hitbox;
            if (auto it = cfg.boneBindings.find("pat2"); it != cfg.boneBindings.end()) cfg.pat2Bone = it->second.hitbox;
            if (auto it = cfg.boneBindings.find("talk"); it != cfg.boneBindings.end()) cfg.talkBone = it->second.hitbox;
            if (auto it = cfg.boneBindings.find("talk2"); it != cfg.boneBindings.end()) cfg.talk2Bone = it->second.hitbox;
            if (auto it = cfg.boneBindings.find("look"); it != cfg.boneBindings.end()) cfg.lookBone = it->second.hitbox;
            if (auto it = cfg.boneBindings.find("cheek"); it != cfg.boneBindings.end()) cfg.cheekBone = it->second.hitbox;

            // softMask
            if (def.contains("softMask")) {
                const auto& sm = def["softMask"];
                if (sm.is_boolean() && !sm.get<bool>()) {
                    cfg.softMask.disabled = true;
                } else if (sm.is_object()) {
                    cfg.softMask.bgMaskSlot = readStringKey(sm, "bgMaskSlot", cfg.softMask.bgMaskSlot);
                    cfg.softMask.chaMaskSlot = readStringKey(sm, "chaMaskSlot", cfg.softMask.chaMaskSlot);
                    cfg.softMask.bgLightPrefix = readStringKey(sm, "bgLightPrefix", cfg.softMask.bgLightPrefix);
                    cfg.softMask.chaLightPrefix = readStringKey(sm, "chaLightPrefix", cfg.softMask.chaLightPrefix);
                    tryReadFloatKey(sm, "softness", cfg.softMask.softness);
                }
            }

            // extraScenes
            if (def.contains("extraScenes") && def["extraScenes"].is_object()) {
                for (auto it = def["extraScenes"].begin(); it != def["extraScenes"].end(); ++it) {
                    ExtraSceneConfig sc;
                    sc.resourceName = it.key();
                    if (it.value().is_object()) sc.zIndex = readIntKey(it.value(), "zIndex", 0);
                    cfg.extraScenes.push_back(std::move(sc));
                }
            }

            // slotOverrides (numeric shorthand or object)
            if (def.contains("slotOverrides") && def["slotOverrides"].is_object()) {
                const auto& so = def["slotOverrides"];
                // Match CharacterObject.js order: wildcard patterns first, exact names second
                auto parseEntry = [&](const std::string& pat, const json& raw) {
                    SlotOverrideRule r;
                    r.pattern = pat;
                    if (raw.is_number()) {
                        r.hasAlphaMult = true;
                        r.alphaMult = raw.get<float>();
                    } else if (raw.is_object()) {
                        if (raw.contains("visible") && raw["visible"].is_boolean()) {
                            r.hasVisible = true;
                            r.visible = raw["visible"].get<bool>();
                        }
                        if (raw.contains("alphaMult") && raw["alphaMult"].is_number()) {
                            r.hasAlphaMult = true;
                            r.alphaMult = raw["alphaMult"].get<float>();
                        } else if (raw.contains("alpha") && raw["alpha"].is_number()) {
                            r.hasAlphaMult = true;
                            r.alphaMult = raw["alpha"].get<float>();
                        }
                        if (raw.contains("forceAlpha") && raw["forceAlpha"].is_number()) {
                            r.hasForceAlpha = true;
                            r.forceAlpha = std::clamp(raw["forceAlpha"].get<float>(), 0.0f, 1.0f);
                        }
                        if (raw.contains("tint") && raw["tint"].is_array() && raw["tint"].size() >= 3) {
                            float t0 = 1.0f, t1 = 1.0f, t2 = 1.0f;
                            if (tryReadFloat(raw["tint"][0], t0) &&
                                tryReadFloat(raw["tint"][1], t1) &&
                                tryReadFloat(raw["tint"][2], t2)) {
                                r.hasTint = true;
                                r.tint = {t0, t1, t2};
                            }
                        }
                    }
                    if (r.hasVisible || r.hasAlphaMult || r.hasForceAlpha || r.hasTint) {
                        cfg.slotOverrides.push_back(std::move(r));
                    }
                };
                for (auto it = so.begin(); it != so.end(); ++it) {
                    if (it.key().find('*') != std::string::npos) parseEntry(it.key(), it.value());
                }
                for (auto it = so.begin(); it != so.end(); ++it) {
                    if (it.key().find('*') == std::string::npos) parseEntry(it.key(), it.value());
                }
            }

            // introCuts
            if (def.contains("introCuts") && def["introCuts"].is_array()) {
                for (const auto& c : def["introCuts"]) {
                    if (!c.is_object()) continue;
                    IntroCut cut;
                    cut.name = readStringKey(c, "name");
                    tryReadFloatKey(c, "start", cut.start);
                    tryReadFloatKey(c, "end", cut.end);
                    if (c.contains("seed") && c["seed"].is_number()) {
                        cut.hasSeed = true;
                        cut.seed = c["seed"].get<int>();
                    }
                    cfg.introCuts.push_back(std::move(cut));
                }
            }

            // maskCameraTrack
            if (def.contains("maskCameraTrack") && def["maskCameraTrack"].is_object()) {
                const auto& mct = def["maskCameraTrack"];
                cfg.maskCameraTrack.beforeZoom = parseMaskPhase(mct, "beforeZoom", {true, true, false, 1.0f});
                cfg.maskCameraTrack.duringZoom = parseMaskPhase(mct, "duringZoom", {true, true, false, 1.0f});
                cfg.maskCameraTrack.afterZoom = parseMaskPhase(mct, "afterZoom", {true, false, false, 1.0f});
                cfg.maskCameraTrack.resetOnIdle = readBoolKey(mct, "resetOnIdle", false);
            }

            // cameraCutThreshold
            if (def.contains("cameraCutThreshold") && def["cameraCutThreshold"].is_object()) {
                const auto& cct = def["cameraCutThreshold"];
                tryReadFloatKey(cct, "position", cfg.cameraCutPosThreshold);
                tryReadFloatKey(cct, "scale", cfg.cameraCutScaleThreshold);
            }

            // bokehTimeline / glitterTimeline fallback from info.json
            if (def.contains("bokehTimeline") && def["bokehTimeline"].is_object()) {
                tryReadFloatKey(def["bokehTimeline"], "zoomStart", cfg.bokehZoomStart);
                tryReadFloatKey(def["bokehTimeline"], "zoomEnd", cfg.bokehZoomEnd);
            }
            if (def.contains("glitterTimeline") && def["glitterTimeline"].is_object()) {
                tryReadFloatKey(def["glitterTimeline"], "zoomEnd", cfg.glitterZoomEnd);
            }

            // postProcess intro/cut timing
            tryReadFloatKey(def, "postProcessIntroMs", cfg.postProcessIntroMs);
            cfg.postProcessCutTransition = readBoolKey(def, "postProcessCutTransition", true);
            tryReadFloatKey(def, "postProcessCutTransitionMs", cfg.postProcessCutTransitionMs);

            // patWaitStart
            if (def.contains("patWaitStart")) {
                const auto& pws = def["patWaitStart"];
                if (pws.is_boolean()) {
                    cfg.patWaitStartPat1 = pws.get<bool>();
                    cfg.patWaitStartPat2 = pws.get<bool>();
                } else if (pws.is_object()) {
                    const bool patFallback = readBoolKey(pws, "pat", true);
                    cfg.patWaitStartPat1 = readBoolKey(pws, "pat1", patFallback);
                    cfg.patWaitStartPat2 = readBoolKey(pws, "pat2", true);
                }
            }

            parsePhysics(def, "lookClamp", cfg.lookClamp);
            cfg.hasPat1Physics = (def.contains("pat1Physics") && def["pat1Physics"].is_object());
            parsePhysics(def, "pat1Physics", cfg.pat1Physics);
            if (def.contains("pat2Physics") && def["pat2Physics"].is_object()) {
                cfg.hasPat2Physics = true;
                parsePhysics(def, "pat2Physics", cfg.pat2Physics);
            }

            cfg.pat1Bounds = parseHitbox(def, "pat1Bounds");
            if (!cfg.pat1Bounds.valid) cfg.pat1Bounds = parseHitbox(def, "patBounds");
            cfg.pat2Bounds = parseHitbox(def, "pat2Bounds");
            cfg.talkBounds = parseHitbox(def, "talkBounds");
            cfg.talk2Bounds = parseHitbox(def, "talk2Bounds");
            cfg.lookBounds = parseHitbox(def, "lookBounds");
            cfg.cheekBounds = parseHitbox(def, "cheekBounds");
            if (!cfg.cheekBounds.valid) cfg.cheekBounds = parseHitbox(def, "chinBounds");

            if (def.contains("subtitle") && def["subtitle"].is_object()) {
                hasInfoSubPosX = tryReadFloatKey(def["subtitle"], "posX", infoSubPosX);
                hasInfoSubPosY = tryReadFloatKey(def["subtitle"], "posY", infoSubPosY);
            }

            if (def.contains("postProcessFiles") && def["postProcessFiles"].is_array()) {
                for (const auto& f : def["postProcessFiles"]) {
                    if (f.is_string()) ppFiles.push_back(f.get<std::string>());
                }
            }
        } catch (const std::exception& ex) {
            cfg.errorMessage = std::string("Failed to parse info.json: ") + ex.what();
            return cfg;
        }
    }

    // 2. Locate .skel and .atlas
    if (!cfg.resourceId.empty()) {
        fs::path candidateSkel = folderPath / utf8ToPath(cfg.resourceId + "_home.skel");
        fs::path candidateAtlas = folderPath / utf8ToPath(cfg.resourceId + "_home.atlas");
        if (fs::exists(candidateSkel, ec)) cfg.skelPath = candidateSkel;
        if (fs::exists(candidateAtlas, ec)) cfg.atlasPath = candidateAtlas;
    }
    if (cfg.skelPath.empty()) cfg.skelPath = findFirstByExtension(folderPath, ".skel");
    if (cfg.atlasPath.empty()) cfg.atlasPath = findFirstByExtension(folderPath, ".atlas");

    if (cfg.skelPath.empty() || cfg.atlasPath.empty()) {
        cfg.errorMessage = "Missing .skel or .atlas in " + pathToUtf8(folderPath);
        return cfg;
    }
    if (cfg.sid.empty()) {
        cfg.sid = pathToUtf8(cfg.skelPath.stem());
    }
    if (cfg.resourceId.empty()) {
        std::string stem = pathToUtf8(cfg.skelPath.stem());
        const std::string suffix = "_home";
        if (stem.size() > suffix.size() && stem.compare(stem.size() - suffix.size(), suffix.size(), suffix) == 0) {
            stem.resize(stem.size() - suffix.size());
        }
        cfg.resourceId = stem;
    }

    // 3. Locate BGM file
    if (!cfg.bgmFile.empty()) {
        fs::path bgmInSub = folderPath / "bgm" / utf8ToPath(cfg.bgmFile);
        fs::path bgmInRoot = folderPath / utf8ToPath(cfg.bgmFile);
        if (fs::exists(bgmInSub, ec)) {
            cfg.bgmPath = bgmInSub;
        } else if (fs::exists(bgmInRoot, ec)) {
            cfg.bgmPath = bgmInRoot;
        }
    }

    // 4. Parse bokeh.json / glitter.json timeline overrides
    {
        json bokehRoot, glitterRoot;
        if (loadJsonFile(folderPath / "bokeh.json", bokehRoot)) {
            parseTimelineFromJson(bokehRoot, cfg.sid, cfg.resourceId, &cfg.bokehZoomStart, &cfg.bokehZoomEnd);
        }
        if (loadJsonFile(folderPath / "glitter.json", glitterRoot)) {
            parseTimelineFromJson(glitterRoot, cfg.sid, cfg.resourceId, nullptr, &cfg.glitterZoomEnd);
        }
    }

    // 5. Parse project.json defaults
    parseProjectDefaults(folderPath, cfg);
    if (hasInfoSubPosX) cfg.defaultSubtitleStyle.posX = infoSubPosX;
    if (hasInfoSubPosY) cfg.defaultSubtitleStyle.posY = infoSubPosY;

    // 6. Parse playRule.json (exact CharacterObject.js resolution)
    {
        json raw;
        if (loadJsonFile(folderPath / "playRule.json", raw) && raw.is_object()) {
            const json emptyObj = json::object();
            const json* charRulePtr = nullptr;
            if (!cfg.sid.empty() && cfg.sid != "default" && raw.contains(cfg.sid) && raw[cfg.sid].is_object()) {
                charRulePtr = &raw[cfg.sid];
            } else if (!cfg.resourceId.empty() && raw.contains(cfg.resourceId) && raw[cfg.resourceId].is_object()) {
                charRulePtr = &raw[cfg.resourceId];
            }
            const json& charRule = charRulePtr ? *charRulePtr : emptyObj;
            const json& defaultRule = (raw.contains("default") && raw["default"].is_object())
                                          ? raw["default"]
                                          : (raw.contains("-1") && raw["-1"].is_object()) ? raw["-1"] : emptyObj;
            const json& extraDefault = (raw.contains("0") && raw["0"].is_object()) ? raw["0"] : emptyObj;

            PlayRuleConfig& pr = cfg.playRule;
            if (const json* s = findRuleValue(charRule, defaultRule, "start")) {
                pr.hasStart = true;
                pr.start = parsePlayArray(*s);
            }
            if (const json* a = findRuleValue(charRule, defaultRule, "additionalanim")) {
                pr.additionalanim = parsePlayArray(*a);
            }
            if (const json* i = findRuleValue(charRule, defaultRule, "idle")) {
                pr.hasIdle = true;
                pr.idle = parsePlayArray(*i);
            }
            if (const json* h = findRuleValue(charRule, defaultRule, "home")) {
                if (h->is_object() && h->contains("main")) {
                    pr.hasHome = true;
                    pr.homeMain = parsePlayArray((*h)["main"]);
                }
            }
            if (const json* ir = findRuleValue(charRule, defaultRule, "idle_r")) {
                pr.idle_r = parseIdleRObj(*ir);
            } else if (extraDefault.contains("idle_r")) {
                pr.idle_r = parseIdleRObj(extraDefault["idle_r"]);
            }

            if (const json* p1 = findRuleValue(charRule, defaultRule, "pat1")) {
                pr.pat1 = parseInteractionObj(*p1);
            } else if (const json* p = findRuleValue(charRule, defaultRule, "pat")) {
                pr.pat1 = parseInteractionObj(*p);
            }

            if (charRule.contains("pat2") && !charRule["pat2"].is_null()) {
                pr.hasPat2 = charRule["pat2"].is_object();
                if (pr.hasPat2) pr.pat2 = parseInteractionObj(charRule["pat2"]);
            } else if (defaultRule.contains("pat2") && !defaultRule["pat2"].is_null()) {
                pr.hasPat2 = defaultRule["pat2"].is_object();
                if (pr.hasPat2) pr.pat2 = parseInteractionObj(defaultRule["pat2"]);
            } else if (extraDefault.contains("pat2") && extraDefault["pat2"].is_object()) {
                pr.hasPat2 = true;
                pr.pat2 = parseInteractionObj(extraDefault["pat2"]);
            }

            if (const json* lk = findRuleValue(charRule, defaultRule, "look")) {
                pr.look = parseInteractionObj(*lk);
            }
            if (const json* ck = findRuleValue(charRule, defaultRule, "cheek")) {
                pr.cheek = parseInteractionObj(*ck);
            } else if (const json* ch = findRuleValue(charRule, defaultRule, "chin")) {
                pr.cheek = parseInteractionObj(*ch);
            }

            if (const json* tm = findRuleValue(charRule, defaultRule, "talkMix")) {
                if (tm->is_object()) {
                    for (auto it = tm->begin(); it != tm->end(); ++it) {
                        if (!it.value().is_object()) continue;
                        TalkMixEntry entry;
                        entry.slot = readIntKey(it.value(), "slot", 0);
                        entry.hasIn = tryReadFloatKey(it.value(), "in", entry.inMix);
                        entry.hasOut = tryReadFloatKey(it.value(), "out", entry.outMix);
                        pr.talkMix[it.key()] = entry;
                    }
                }
            }

            // Mirror legacy compatibility fields
            cfg.startAnims = pr.start;
            cfg.idleAnims = pr.idle;
            cfg.additionalAnims = pr.additionalanim;
            cfg.patRule = pr.pat1;
            cfg.lookRule = pr.look;
            cfg.cheekRule = pr.cheek;
        }
    }

    // 7. Parse subtitles.json
    {
        json root;
        if (loadJsonFile(folderPath / "subtitles.json", root)) {
            const json* arr = nullptr;
            if (root.is_array()) {
                arr = &root;
            } else if (root.is_object()) {
                if (!cfg.sid.empty() && root.contains(cfg.sid) && root[cfg.sid].is_array()) arr = &root[cfg.sid];
                else if (!cfg.resourceId.empty() && root.contains(cfg.resourceId) && root[cfg.resourceId].is_array()) arr = &root[cfg.resourceId];
                else if (root.contains("default") && root["default"].is_array()) arr = &root["default"];
            }
            if (arr) {
                const std::string voiceSub = !cfg.voiceRedirect.empty() ? cfg.voiceRedirect : cfg.resourceId;
                const fs::path flatVoiceDir = folderPath / "voice";
                const fs::path legacyVoiceDir = voiceSub.empty() ? fs::path{} : (folderPath / "voice" / "jp" / utf8ToPath(voiceSub));
                auto resolveSubAudio = [&](const std::string& rawFile) -> fs::path {
                    if (rawFile.empty()) return {};
                    std::string resolved = rawFile;
                    if (auto it = cfg.audioPathRedirect.find(rawFile); it != cfg.audioPathRedirect.end()) {
                        resolved = it->second;
                    }
                    const std::string lowerRes = toLowerAscii(resolved);
                    std::vector<std::string> names = {resolved};
                    if (lowerRes != resolved) names.push_back(lowerRes);
                    const fs::path rp(lowerRes);
                    const std::string stem = pathToUtf8(rp.stem());
                    const std::string ext = pathToUtf8(rp.extension());
                    if (stem.size() > 2 && stem.ends_with("_1")) {
                        names.push_back(stem.substr(0, stem.size() - 2) + ext);
                    } else if (!stem.empty()) {
                        names.push_back(stem + "_1" + ext);
                    }
                    for (const auto& dir : {flatVoiceDir, legacyVoiceDir}) {
                        if (dir.empty()) continue;
                        for (const auto& n : names) {
                            fs::path candidate = dir / utf8ToPath(n);
                            if (fs::exists(candidate, ec)) return candidate;
                        }
                    }
                    return {};
                };

                for (const auto& item : *arr) {
                    if (!item.is_object()) continue;
                    SubtitleLine line;
                    line.anim = readStringKey(item, "anim");
                    line.file = readStringKey(item, "file");
                    line.subtitle = readStringKey(item, "subtitle");
                    line.append = readBoolKey(item, "append", false);
                    line.reset = readBoolKey(item, "reset", false);
                    tryReadFloatKey(item, "charSpeedMs", line.charSpeedMs);
                    if (!line.file.empty()) {
                        line.audioPath = resolveSubAudio(line.file);
                    }
                    cfg.subtitles.push_back(std::move(line));
                }
            }
        }
    }

    // 8. Load URP post-processing configs
    if (!ppFiles.empty()) {
        loadPostProcessFiles(folderPath, ppFiles, cfg.postProcess);
    }

    cfg.valid = true;
    return cfg;
}

bool applyPlayRuleJson(const std::string& resolvedRuleJson, CharacterConfig& cfg) {
    json raw = json::parse(resolvedRuleJson, nullptr, false);
    if (raw.is_discarded() || !raw.is_object()) return false;

    PlayRuleConfig& pr = cfg.playRule;
    if (raw.contains("start")) {
        pr.hasStart = !raw["start"].is_null();
        pr.start = pr.hasStart ? parsePlayArray(raw["start"]) : std::vector<PlayEntry>{};
    }
    if (raw.contains("additionalanim")) {
        pr.additionalanim = raw["additionalanim"].is_array()
                                ? parsePlayArray(raw["additionalanim"])
                                : std::vector<PlayEntry>{};
    }
    if (raw.contains("idle")) {
        pr.hasIdle = !raw["idle"].is_null();
        pr.idle = pr.hasIdle ? parsePlayArray(raw["idle"]) : std::vector<PlayEntry>{};
    }
    if (raw.contains("home") && raw["home"].is_object() && raw["home"].contains("main")) {
        pr.hasHome = true;
        pr.homeMain = parsePlayArray(raw["home"]["main"]);
    } else if (raw.contains("idle") && raw["idle"].is_array() && !pr.hasHome) {
        pr.homeMain = pr.idle;
    }
    if (raw.contains("idle_r") && !raw["idle_r"].is_null()) {
        pr.idle_r = parseIdleRObj(raw["idle_r"]);
    }

    if (raw.contains("pat1") && raw["pat1"].is_object()) {
        pr.pat1 = parseInteractionObj(raw["pat1"]);
    } else if (raw.contains("pat") && raw["pat"].is_object()) {
        pr.pat1 = parseInteractionObj(raw["pat"]);
    }

    if (raw.contains("pat2")) {
        pr.hasPat2 = raw["pat2"].is_object();
        pr.pat2 = pr.hasPat2 ? parseInteractionObj(raw["pat2"]) : InteractionPlayRule{};
    }

    if (raw.contains("look") && raw["look"].is_object()) {
        pr.look = parseInteractionObj(raw["look"]);
    }
    if (raw.contains("cheek") && raw["cheek"].is_object()) {
        pr.cheek = parseInteractionObj(raw["cheek"]);
    } else if (raw.contains("chin") && raw["chin"].is_object()) {
        pr.cheek = parseInteractionObj(raw["chin"]);
    }

    if (raw.contains("talkMix") && raw["talkMix"].is_object()) {
        pr.talkMix.clear();
        const auto& tm = raw["talkMix"];
        for (auto it = tm.begin(); it != tm.end(); ++it) {
            if (!it.value().is_object()) continue;
            TalkMixEntry entry;
            entry.slot = readIntKey(it.value(), "slot", 0);
            entry.hasIn = tryReadFloatKey(it.value(), "in", entry.inMix);
            entry.hasOut = tryReadFloatKey(it.value(), "out", entry.outMix);
            pr.talkMix[it.key()] = entry;
        }
    }

    cfg.startAnims = pr.start;
    cfg.idleAnims = pr.idle;
    cfg.additionalAnims = pr.additionalanim;
    cfg.patRule = pr.pat1;
    cfg.lookRule = pr.look;
    cfg.cheekRule = pr.cheek;
    return true;
}

bool saveHitboxAndSubtitleToInfoJson(const CharacterConfig& cfg, std::string* outErr) {
    if (cfg.rootDir.empty()) {
        if (outErr) *outErr = "Empty rootDir";
        return false;
    }
    try {
        const fs::path infoPath = cfg.rootDir / "info.json";
        json root = json::object();
        loadJsonFile(infoPath, root);
        if (!root.is_object()) root = json::object();

        const std::string targetKey =
            (!cfg.sid.empty() && root.contains(cfg.sid) && root[cfg.sid].is_object())
                ? cfg.sid : "default";
        if (!root.contains(targetKey) || !root[targetKey].is_object()) {
            root[targetKey] = json::object();
        }
        json& dst = root[targetKey];

        auto roundDec = [](float v, int dec) -> double {
            const double s = std::pow(10.0, dec);
            return std::round(static_cast<double>(v) * s) / s;
        };
        auto patchBound = [&](const char* key, const HitboxBounds& hb) {
            if (hb.valid) {
                dst[key] = json::array({
                    roundDec(hb.halfW, 4), roundDec(hb.halfH, 4),
                    roundDec(hb.offsetX, 4), roundDec(hb.offsetY, 4),
                    roundDec(hb.angle, 4)
                });
            }
        };
        patchBound("pat1Bounds", cfg.pat1Bounds);
        patchBound("pat2Bounds", cfg.pat2Bounds);
        patchBound("talkBounds", cfg.talkBounds);
        patchBound("talk2Bounds", cfg.talk2Bounds);
        patchBound("lookBounds", cfg.lookBounds);
        patchBound("cheekBounds", cfg.cheekBounds);

        if (!dst.contains("subtitle") || !dst["subtitle"].is_object()) {
            dst["subtitle"] = json::object();
        }
        dst["subtitle"]["posX"] = roundDec(cfg.defaultSubtitleStyle.posX, 2);
        dst["subtitle"]["posY"] = roundDec(cfg.defaultSubtitleStyle.posY, 2);

        std::error_code ec;
        fs::create_directories(infoPath.parent_path(), ec);
        fs::path tmpPath = infoPath;
        tmpPath += ".tmp";
        {
            std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
            if (!ofs) {
                if (outErr) *outErr = "Open failed: " + pathToUtf8(tmpPath);
                return false;
            }
            ofs << root.dump(2) << '\n';
            if (!ofs.good()) {
                if (outErr) *outErr = "Write failed: " + pathToUtf8(tmpPath);
                return false;
            }
        }
        fs::rename(tmpPath, infoPath, ec);
        if (ec) {
            std::error_code ec2;
            fs::copy_file(tmpPath, infoPath, fs::copy_options::overwrite_existing, ec2);
            fs::remove(tmpPath, ec2);
            if (ec2) {
                if (outErr) *outErr = "Rename failed: " + ec2.message();
                return false;
            }
        }
        return true;
    } catch (const std::exception& ex) {
        if (outErr) *outErr = ex.what();
        return false;
    }
}

} // namespace ba
